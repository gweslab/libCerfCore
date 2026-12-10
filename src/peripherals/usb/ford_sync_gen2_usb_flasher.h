#pragma once

#include "../../boot/sec_container.h"
#include "../../storage/mapped_file.h"
#include "usb_host.h"

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace cerfcore {

class CerfEmulator;

class FordSyncGen2UsbFlasher final : public UsbHost {
public:
    FordSyncGen2UsbFlasher(CerfEmulator& emu, std::string package) : emu_(emu), package_(std::move(package)) {}

    static constexpr char kTypeId[] = "ford_flasher";

    static UsbHostType Type(CerfEmulator& emu);

    InsertedItem Item() const override;
    bool         Open(UsbHostLink& link, Lost lost, UsbHostFailure& failure) override;
    void         Close() override {}
    bool         ResumesLink() const override { return true; }
    void         SaveState(StateWriter& w) const override;
    void         RestoreState(StateReader& r) override;

private:
    enum class DlPhase { kNone, kTxnInfo, kImgHdr, kCat, kSegment, kDone };

    void LinkEnumerated(const UsbEnumeration& enumeration) override;
    void LinkLost() override { dl_ = DlPhase::kNone; }
    void TransferDone(const UsbTransfer& transfer, UsbTransferStatus status) override;

    void FindBulkEndpoints(const std::vector<uint8_t>& configuration);
    void SubmitIn();
    void SubmitOut();
    void ReadPackage(uint64_t offset, std::vector<uint8_t>& out, uint32_t n);
    void OnBulkIn(const uint8_t* data, uint32_t len);
    void SendTxnInfo(std::vector<uint8_t>& out);
    void SendImgHdr(std::vector<uint8_t>& out);
    void SendCat(std::vector<uint8_t>& out);
    void SendSeg(std::vector<uint8_t>& out);

    CerfEmulator&               emu_;
    mutable std::mutex          package_mtx_;
    std::string                 package_;
    std::unique_ptr<MappedFile> file_;
    SecContainer                sec_;
    UsbHostLink*                link_          = nullptr;
    DlPhase                     dl_            = DlPhase::kNone;
    uint64_t                    cat_off_       = 0;
    uint32_t                    cat_remaining_ = 0;
    uint64_t                    seg_off_       = 0;
    uint32_t                    seg_remaining_ = 0;
    uint32_t                    segment_left_  = 0;
    uint32_t                    in_ep_         = 0;
    uint32_t                    out_ep_        = 0;
    uint32_t                    in_packet_     = 0;
};

}
