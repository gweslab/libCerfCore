#include "ford_sync_gen2_usb_flasher.h"

#include <cerfcore/core/byte_order.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/core/log.h>
#include <cerfcore/state/state_stream.h>
#include "usb_device.h"

#include <algorithm>
#include <memory>
#include <utility>

namespace cerfcore {

namespace {

using cerf::le::Put32;
using cerf::le::U16;
using cerf::le::U32;

constexpr char     kName[]           = "[Ford Sync 2] Factory Flashing Tool";
constexpr char     kChooseImage[]    = "choose_image";
constexpr char     kPackageRequest[] = "sec_package";
constexpr char     kOpenFailed[]     = "sec_package_open_failed";
constexpr uint32_t kFordSig          = 0xCB00C001u;
constexpr uint16_t kConfiguration    = 1u;
constexpr uint32_t kTagConfigure     = 1u;
constexpr uint32_t kTagIn            = 2u;
constexpr uint32_t kTagOut           = 3u;
constexpr uint32_t kReceiveChunk     = 0x1FFFu;
constexpr uint64_t kImageHeaderBytes = 0x80u;

uint64_t DownloadEnd(const SecHeader& sec) {
    const uint64_t payload_end = uint64_t{sec.pkcs7_off} + sec.cat_len + sec.sgm_size;
    return std::max(payload_end, kImageHeaderBytes);
}

}

UsbHostType FordSyncGen2UsbFlasher::Type(CerfEmulator& emu) {
    UsbHostType type;
    type.insertable   = InsertableType{kTypeId, kName, {InsertCommand{kChooseImage, {}}}};
    type.request_id   = kPackageRequest;
    type.request_kind = MachineRequestKind::kPath;
    type.extensions   = {"sec"};
    type.create       = [&emu](const std::string& package) {
        return std::make_unique<FordSyncGen2UsbFlasher>(emu, package);
    };
    return type;
}

InsertedItem FordSyncGen2UsbFlasher::Item() const {
    std::lock_guard<std::mutex> lk(package_mtx_);
    return InsertedItem{kTypeId, kName, StorageCardFacts{package_, file_ ? file_->Size() : 0u}};
}

bool FordSyncGen2UsbFlasher::Open(UsbHostLink& link, Lost, UsbHostFailure& failure) {
    std::lock_guard<std::mutex> lk(package_mtx_);
    if (!file_) {
        auto         file = std::make_unique<MappedFile>();
        SecContainer sec;
        if (!file->Open(package_) || !sec.Open(*file) || file->Size() < DownloadEnd(sec.Header())) {
            LOG(UsbOtg, "[USBHOST] Ford flasher: %s is not a readable .sec package\n", package_.c_str());
            failure = UsbHostFailure{kOpenFailed, 0u, package_};
            return false;
        }
        file_ = std::move(file);
        sec_  = sec;
    }
    link_ = &link;
    return true;
}

void FordSyncGen2UsbFlasher::LinkEnumerated(const UsbEnumeration& enumeration) {
    dl_ = DlPhase::kNone;
    FindBulkEndpoints(enumeration.configuration);
    if (in_ep_ == 0u || out_ep_ == 0u) {
        LOG(UsbOtg, "[USBHOST] the Ford device configuration has no bulk IN and OUT endpoint pair\n");
        return;
    }
    UsbTransfer configure;
    configure.tag     = kTagConfigure;
    configure.control = true;
    UsbDevice::SetupPacket{0u, UsbDevice::kReqSetConfiguration, kConfiguration, 0u, 0u}.Encode(configure.setup);
    link_->Submit(std::move(configure));
}

void FordSyncGen2UsbFlasher::TransferDone(const UsbTransfer& transfer, UsbTransferStatus status) {
    if (status != UsbTransferStatus::kDone) {
        LOG(UsbOtg, "[USBHOST] Ford transfer %u ended with status %u\n", transfer.tag, static_cast<unsigned>(status));
        return;
    }
    switch (transfer.tag) {
    case kTagConfigure:
        LOG(UsbOtg, "[USBHOST] device CONFIGURED - enumeration complete\n");
        SubmitIn();
        break;
    case kTagIn:
        OnBulkIn(transfer.data.data(), transfer.actual);
        SubmitIn();
        break;
    default:
        SubmitOut();
        break;
    }
}

void FordSyncGen2UsbFlasher::SaveState(StateWriter& w) const {
    const uint32_t package_bytes = static_cast<uint32_t>(package_.size());
    w.Write("ford_sec_package_bytes", package_bytes);
    w.WriteBytes("ford_sec_package", package_.data(), package_bytes);
    w.Write<uint8_t>("dl", static_cast<uint8_t>(dl_));
    w.Write("cat_off", cat_off_);
    w.Write("cat_remaining", cat_remaining_);
    w.Write("seg_off", seg_off_);
    w.Write("seg_remaining", seg_remaining_);
    w.Write("segment_left", segment_left_);
    w.Write("in_ep", in_ep_);
    w.Write("out_ep", out_ep_);
    w.Write("in_packet", in_packet_);
}

void FordSyncGen2UsbFlasher::RestoreState(StateReader& r) {
    uint32_t package_bytes = 0u;
    r.Read("ford_sec_package_bytes", package_bytes);
    std::string package(package_bytes, '\0');
    r.ReadBytes("ford_sec_package", package.data(), package_bytes);
    {
        std::lock_guard<std::mutex> lk(package_mtx_);
        if (package != package_) {
            file_.reset();
            package_ = std::move(package);
        }
    }
    uint8_t d = 0;
    r.Read("dl", d);
    dl_ = static_cast<DlPhase>(d);
    r.Read("cat_off", cat_off_);
    r.Read("cat_remaining", cat_remaining_);
    r.Read("seg_off", seg_off_);
    r.Read("seg_remaining", seg_remaining_);
    r.Read("segment_left", segment_left_);
    r.Read("in_ep", in_ep_);
    r.Read("out_ep", out_ep_);
    r.Read("in_packet", in_packet_);
}

void FordSyncGen2UsbFlasher::FindBulkEndpoints(const std::vector<uint8_t>& configuration) {
    in_ep_     = 0u;
    out_ep_    = 0u;
    in_packet_ = 0u;
    UsbDevice::ForEachDescriptor(configuration, [this](const uint8_t* d, uint32_t length) {
        if (d[UsbDevice::kDescOffType] != UsbDevice::kDescEndpoint || length < UsbDevice::kEpDescSize) return;
        const uint8_t address    = d[UsbDevice::kEpDescOffAddress];
        const uint8_t attributes = d[UsbDevice::kEpDescOffAttributes];
        LOG(UsbOtg, "[USBHOST] endpoint addr=0x%02X attr=0x%02X\n", address, attributes);
        if ((attributes & UsbDevice::kEpAttrTransferTypeMask) != UsbDevice::kEpAttrBulk) return;
        const uint32_t number = address & UsbDevice::kEpAddressNumberMask;
        if ((address & UsbDevice::kEpAddressIn) == 0u) {
            if (out_ep_ == 0u) out_ep_ = number;
            return;
        }
        if (in_ep_ != 0u) return;
        in_ep_     = number;
        in_packet_ = U16(d, UsbDevice::kEpDescOffMaxPacket) & UsbDevice::kEpMaxPacketMask;
    });
    if (in_packet_ == 0u) in_ep_ = 0u;
}

void FordSyncGen2UsbFlasher::SubmitIn() {
    UsbTransfer t;
    t.tag = kTagIn;
    t.ep  = in_ep_;
    t.in  = true;
    t.data.assign(in_packet_, 0u);
    link_->Submit(std::move(t));
}

void FordSyncGen2UsbFlasher::SubmitOut() {
    UsbTransfer t;
    t.tag = kTagOut;
    t.ep  = out_ep_;
    switch (dl_) {
        case DlPhase::kTxnInfo: SendTxnInfo(t.data); break;
        case DlPhase::kImgHdr:  SendImgHdr(t.data);  break;
        case DlPhase::kCat:     SendCat(t.data);     break;
        case DlPhase::kSegment: SendSeg(t.data);     break;
        default:                return;
    }
    link_->Submit(std::move(t));
}

void FordSyncGen2UsbFlasher::ReadPackage(uint64_t offset, std::vector<uint8_t>& out, uint32_t n) {
    out.resize(n);
    const size_t got = file_->Read(offset, out.data(), n);
    if (got != n) {
        emu_.Get<Fatal>().UserError("Ford flasher: the .sec package ends at 0x%llX inside a %u-byte piece",
                                    static_cast<unsigned long long>(offset + got), n);
    }
}

void FordSyncGen2UsbFlasher::OnBulkIn(const uint8_t* data, uint32_t len) {
    const uint32_t sig = (len >= 4) ? U32(data) : 0u;
    if (dl_ == DlPhase::kNone && sig == kFordSig) {
        LOG(UsbOtg, "[USBHOST] Ford download request (%u B) -> sending TransactionInfo\n", len);
        dl_ = DlPhase::kTxnInfo;
        SubmitOut();
    }
}

void FordSyncGen2UsbFlasher::SendTxnInfo(std::vector<uint8_t>& out) {
    const SecHeader& sec = sec_.Header();
    out.assign(60, 0u);
    uint8_t* dst = out.data();
    Put32(dst + 0x00, kFordSig);
    Put32(dst + 0x04, 60);
    Put32(dst + 0x0C, sec.file_size);
    Put32(dst + 0x10, sec.chunk_stride);
    Put32(dst + 0x14, 1);
    Put32(dst + 0x18, 0);
    dl_ = DlPhase::kImgHdr;
    LOG(UsbOtg, "[USBHOST] sent TransactionInfo (download+flash, SegSize=0x%X ImageSize=0x%X)\n", sec.chunk_stride,
        sec.file_size);
}

void FordSyncGen2UsbFlasher::SendImgHdr(std::vector<uint8_t>& out) {
    ReadPackage(0, out, static_cast<uint32_t>(kImageHeaderBytes));
    const SecHeader& sec = sec_.Header();
    cat_off_       = sec.pkcs7_off;
    cat_remaining_ = sec.cat_len;
    seg_remaining_ = sec.sgm_size;
    dl_            = DlPhase::kCat;
    LOG(UsbOtg, "[USBHOST] sent image header (ImageType=0x%X CAT@0x%llX len=0x%X)\n", sec.image_type,
        static_cast<unsigned long long>(cat_off_), cat_remaining_);
}

void FordSyncGen2UsbFlasher::SendCat(std::vector<uint8_t>& out) {
    const uint32_t n = std::min(kReceiveChunk, cat_remaining_);
    ReadPackage(cat_off_, out, n);
    cat_off_       += n;
    cat_remaining_ -= n;
    if (cat_remaining_ == 0) {
        seg_off_      = cat_off_;
        segment_left_ = sec_.Header().chunk_stride;
        dl_           = DlPhase::kSegment;
        LOG(UsbOtg, "[USBHOST] CAT sent -> segment phase (payload @0x%llX len=0x%X)\n",
            static_cast<unsigned long long>(seg_off_), seg_remaining_);
    }
}

void FordSyncGen2UsbFlasher::SendSeg(std::vector<uint8_t>& out) {
    const uint32_t n = std::min({kReceiveChunk, seg_remaining_, segment_left_});
    ReadPackage(seg_off_, out, n);
    seg_off_       += n;
    seg_remaining_ -= n;
    segment_left_  -= n;
    if (segment_left_ == 0) segment_left_ = sec_.Header().chunk_stride;
    if (seg_remaining_ == 0) {
        dl_ = DlPhase::kDone;
        LOG(UsbOtg, "[USBHOST] payload sent\n");
    }
}

}
