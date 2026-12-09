#include "casio_companion_usb_control.h"

#include <cerfcore/cpu/emulated_memory.h>
#include <cerfcore/state/state_stream.h>

#include <array>

namespace cerfcore {

namespace {

constexpr uint32_t kOffUnitEnable  = 0x1300u;
constexpr uint32_t kOffDmaEnable   = 0x1308u;
constexpr uint32_t kOffDmaStart    = 0x130Cu;
constexpr uint32_t kOffDmaDir      = 0x1310u;
constexpr uint32_t kOffDma1318     = 0x1318u;
constexpr uint32_t kOffDmaLength   = 0x131Cu;
constexpr uint32_t kOffDmaAddress  = 0x1320u;
constexpr uint32_t kOffStatus      = 0x1324u;
constexpr uint32_t kOffDmaAck      = 0x1328u;
constexpr uint32_t kOffIntEnable   = 0x132Cu;
constexpr uint32_t kOffReset       = 0x1338u;
constexpr uint32_t kOffCoreEnable  = 0x1444u;
constexpr uint32_t kOffCoreCmd     = 0x1448u;
constexpr uint32_t kOffPortStat    = 0x1454u;
constexpr uint32_t kOffStall       = 0x1460u;
constexpr uint32_t kOffIntStat0    = 0x1464u;
constexpr uint32_t kOffIntMask0    = 0x1470u;
constexpr uint32_t kOffIntClear0   = 0x147Cu;
constexpr uint32_t kOffEp1Request  = 0x1488u;
constexpr uint32_t kOffFifoClear   = 0x148Cu;
constexpr uint32_t kOffValidate    = 0x1490u;
constexpr uint32_t kOffWord1494    = 0x1494u;
constexpr uint32_t kOffWord14C0    = 0x14C0u;
constexpr uint32_t kOffSetupFifo   = 0x14CCu;
constexpr uint32_t kOffEp2Data     = 0x14D4u;
constexpr uint32_t kOffEp3Data     = 0x14E0u;
constexpr uint32_t kOffDescriptors = 0x1500u;
constexpr uint32_t kOffWord1530    = 0x1530u;
constexpr uint32_t kOffConfigValue = 0x1534u;
constexpr uint32_t kBitOn          = 0x1u;
constexpr uint32_t kDmaStart       = 0x1u;
constexpr uint32_t kDmaAbort       = 0x10u;
constexpr uint32_t kDmaTx          = 0x1u;
constexpr uint32_t kDoneRx         = 0x1u;
constexpr uint32_t kDoneTx         = 0x2u;
constexpr uint32_t kDoneBits       = kDoneRx | kDoneTx;
constexpr uint32_t kStatusEp2Data  = 0x4u;
constexpr uint32_t kStatusEp1Ready = 0x8u;
constexpr uint32_t kStatusCore     = 0x10u;
constexpr uint32_t kCmdEp1Off      = 0x2u;
constexpr uint32_t kStallEp0       = 0x8u;
constexpr uint32_t kIntMaskBits    = 0xFFu;
constexpr uint32_t kIntEnableBits  = 0x1Fu;
constexpr uint32_t kFifoClearBits  = 0x3Fu;
constexpr uint32_t kValidateBits   = 0x17u;
constexpr uint32_t kEp1RequestOn   = 0x85u;
constexpr uint32_t kEp1RequestBit  = 0x80u;
constexpr uint32_t kWord1494Set    = 0x1u;
constexpr uint32_t kWord1494Run    = 0x2u;
constexpr uint32_t kWord1494Clear  = 0xFFFFFFFEu;
constexpr uint32_t kWord14C0Init   = 0x22u;
constexpr uint32_t kBusAddressMask = 0x1FFFFFFFu;
constexpr uint32_t kByteMask       = 0xFFu;

bool InWordArray(uint32_t off, uint32_t first, uint32_t count) {
    return off >= first && off < first + 4u * count && (off & 3u) == 0u;
}

bool InDescriptorRam(uint32_t off) {
    return InWordArray(off, kOffDescriptors, CasioCompanionUsbFunction::kDescriptorWords) && off != kOffWord1530 &&
           off != kOffConfigValue;
}

}

void CasioCompanionUsbControl::Init(EmulatedMemory& memory, std::function<void()> changed) {
    memory_ = &memory;
    function_.Init([this] { return unit_enable_ == kBitOn && board_pull_up_(); }, std::move(changed));
}

void CasioCompanionUsbControl::PowerOn() {
    unit_enable_ = 0u;
    reset_       = 0u;
    core_enable_ = 0u;
    dma_enable_  = 0u;
    dma_dir_     = 0u;
    dma_len_     = 0u;
    dma_addr_    = 0u;
    dma_done_    = 0u;
    int_enable_  = 0u;
    ep1_request_ = 0u;
    for (uint32_t& m : int_mask_) m = 0u;
    function_.PowerOn();
    function_.PullUpChanged();
}

uint32_t CasioCompanionUsbControl::CoreInterrupts() const {
    uint32_t pending = 0u;
    for (uint32_t i = 0; i < kIntMasks; ++i) pending |= function_.IntStat(i) & ~int_mask_[i] & kIntMaskBits;
    return pending;
}

uint32_t CasioCompanionUsbControl::Status() const {
    uint32_t status = dma_done_;
    if (function_.Ep2Ready()) status |= kStatusEp2Data;
    if ((ep1_request_ & kEp1RequestBit) != 0u && function_.Ep1Free()) status |= kStatusEp1Ready;
    if (CoreInterrupts() != 0u) status |= kStatusCore;
    return status;
}

bool CasioCompanionUsbControl::IrqPending() const { return (Status() & int_enable_) != 0u; }

bool CasioCompanionUsbControl::RunDma() {
    std::array<uint8_t, CasioCompanionUsbFunction::kFifoBytes> buffer{};
    const uint32_t pa = dma_addr_ & kBusAddressMask;
    const bool     tx = (dma_dir_ & kDmaTx) != 0u;
    if (dma_len_ > buffer.size() || !memory_->CanCopyRange(pa, dma_len_, !tx)) return false;
    if (tx) {
        if (!function_.Ep1Free()) return false;
        memory_->CopyOut(pa, buffer.data(), dma_len_);
        function_.FillEp1(buffer.data(), dma_len_);
        dma_done_ |= kDoneTx;
        return true;
    }
    function_.TakeEp2(buffer.data(), dma_len_);
    memory_->CopyIn(pa, buffer.data(), dma_len_);
    dma_done_ |= kDoneRx;
    return true;
}

bool CasioCompanionUsbControl::ReadCore(uint32_t companion_off, uint32_t& out) {
    if (InWordArray(companion_off, kOffIntMask0, kIntMasks)) {
        out = int_mask_[(companion_off - kOffIntMask0) / 4u];
        return true;
    }
    if (InWordArray(companion_off, kOffIntStat0, kIntMasks)) {
        out = function_.IntStat((companion_off - kOffIntStat0) / 4u);
        return true;
    }
    if (InWordArray(companion_off, kOffIntClear0, kIntMasks)) {
        out = function_.IntStat((companion_off - kOffIntClear0) / 4u);
        return true;
    }
    switch (companion_off) {
        case kOffCoreEnable:  out = core_enable_;               return true;
        case kOffConfigStat:  out = function_.ConfigStatus();   return true;
        case kOffPortStat:    out = function_.PortStatus();     return true;
        case kOffStall:       out = 0u;                         return true;
        case kOffEp1Request:  out = ep1_request_;               return true;
        case kOffFifoClear:   out = 0u;                         return true;
        case kOffValidate:    out = 0u;                         return true;
        case kOffEp2Count:    out = function_.Ep2Count();       return true;
        case kOffWord1530:    out = 0u;                         return true;
        case kOffConfigValue: out = function_.Configuration();  return true;
        case kOffSetupFifo:   out = function_.ReadSetupByte();  return true;
        case kOffEp2Data:     out = function_.ReadEp2Byte();    return true;
        default: return false;
    }
}

CasioCompanionUsbControl::Access CasioCompanionUsbControl::Read(uint32_t companion_off, uint32_t& out) {
    if (!Owns(companion_off)) return Access::kNotMine;
    switch (companion_off) {
        case kOffDmaStart:  out = 0u;          return Access::kHandled;
        case kOffDmaDir:    out = dma_dir_;    return Access::kHandled;
        case kOffStatus:    out = Status();    return Access::kHandled;
        case kOffIntEnable: out = int_enable_; return Access::kHandled;
        default:            return ReadCore(companion_off, out) ? Access::kHandled : Access::kRejected;
    }
}

bool CasioCompanionUsbControl::WriteDma(uint32_t companion_off, uint32_t value) {
    switch (companion_off) {
        case kOffDmaEnable:
            if (value > kBitOn) return false;
            dma_enable_ = value;
            return true;
        case kOffDmaStart:
            if (value == kDmaStart) return dma_enable_ == kBitOn && RunDma();
            return value == kDmaAbort || value == 0u;
        case kOffDmaDir:
            if (value > kDmaTx) return false;
            dma_dir_ = value;
            return true;
        case kOffDma1318:    return value == 0u;
        case kOffDmaLength:  dma_len_ = value;  return true;
        case kOffDmaAddress: dma_addr_ = value; return true;
        case kOffDmaAck:
            if ((value & ~kDoneBits) != 0u) return false;
            dma_done_ &= ~value;
            return true;
        case kOffIntEnable:
            if ((value & ~kIntEnableBits) != 0u) return false;
            int_enable_ = value;
            return true;
        default: return false;
    }
}

bool CasioCompanionUsbControl::WriteCore(uint32_t companion_off, uint32_t value) {
    if (InDescriptorRam(companion_off)) {
        function_.SetDescriptor((companion_off - kOffDescriptors) / 4u, value);
        return true;
    }
    if (InWordArray(companion_off, kOffIntMask0, kIntMasks)) {
        if ((value & ~kIntMaskBits) != 0u) return false;
        int_mask_[(companion_off - kOffIntMask0) / 4u] = value;
        return true;
    }
    if (InWordArray(companion_off, kOffIntClear0, kIntMasks)) {
        function_.ClearIntStat((companion_off - kOffIntClear0) / 4u, value);
        return true;
    }
    switch (companion_off) {
        case kOffCoreEnable:
            if (value > kBitOn) return false;
            core_enable_ = value;
            return true;
        case kOffCoreCmd:
            if (value != kCmdEp1Off) return false;
            function_.SetEp1Off();
            return true;
        case kOffStall:
            if (value != kStallEp0) return false;
            function_.StallEp0();
            return true;
        case kOffEp1Request:
            if (value != 0u && value != kEp1RequestOn) return false;
            ep1_request_ = value;
            return true;
        case kOffFifoClear:
            if ((value & ~kFifoClearBits) != 0u) return false;
            function_.ClearFifos(value);
            return true;
        case kOffValidate:
            if ((value & ~kValidateBits) != 0u) return false;
            function_.Validate(value);
            return true;
        case kOffEp3Data:
            if ((value & ~kByteMask) != 0u) return false;
            return function_.WriteEp3(static_cast<uint8_t>(value));
        case kOffWord1494: return value == kWord1494Set || value == kWord1494Run || value == kWord1494Clear;
        case kOffWord14C0: return value == kWord14C0Init;
        default:           return WriteDma(companion_off, value);
    }
}

CasioCompanionUsbControl::Access CasioCompanionUsbControl::Write(uint32_t companion_off, uint32_t value) {
    if (!Owns(companion_off)) return Access::kNotMine;
    switch (companion_off) {
        case kOffUnitEnable:
            if (value > kBitOn) return Access::kRejected;
            if (value != unit_enable_) {
                unit_enable_ = value;
                function_.PullUpChanged();
            }
            return Access::kHandled;
        case kOffReset:
            if (value > kBitOn) return Access::kRejected;
            reset_ = value;
            if (value == kBitOn) function_.CoreReset();
            return Access::kHandled;
        default:
            return WriteCore(companion_off, value) ? Access::kHandled : Access::kRejected;
    }
}

void CasioCompanionUsbControl::SaveState(StateWriter& w) {
    w.Write("usb_unit_enable", unit_enable_);
    w.Write("usb_reset", reset_);
    w.Write("usb_core_enable", core_enable_);
    w.Write("usb_dma_enable", dma_enable_);
    w.Write("usb_dma_dir", dma_dir_);
    w.Write("usb_dma_length", dma_len_);
    w.Write("usb_dma_address", dma_addr_);
    w.Write("usb_dma_done", dma_done_);
    w.Write("usb_int_enable", int_enable_);
    w.Write("usb_ep1_request", ep1_request_);
    for (uint32_t m : int_mask_) w.Write("usb_int_mask", m);
    function_.SaveState(w);
}

void CasioCompanionUsbControl::RestoreState(StateReader& r) {
    r.Read("usb_unit_enable", unit_enable_);
    r.Read("usb_reset", reset_);
    r.Read("usb_core_enable", core_enable_);
    r.Read("usb_dma_enable", dma_enable_);
    r.Read("usb_dma_dir", dma_dir_);
    r.Read("usb_dma_length", dma_len_);
    r.Read("usb_dma_address", dma_addr_);
    r.Read("usb_dma_done", dma_done_);
    r.Read("usb_int_enable", int_enable_);
    r.Read("usb_ep1_request", ep1_request_);
    for (uint32_t& m : int_mask_) r.Read("usb_int_mask", m);
    function_.RestoreState(r);
}

}
