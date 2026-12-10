#include "casio_companion_codec_port.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/state/state_stream.h>

namespace cerfcore {

namespace {

constexpr uint32_t kOffCodecCmd   = 0x03C0u;
constexpr uint32_t kOffCodecReady = 0x03C4u;
constexpr uint32_t kOffCodecData  = 0x03F4u;

constexpr uint32_t kCodecWriteBit   = 0x8000u;
constexpr uint32_t kCodecIndexShift = 12u;
constexpr uint32_t kCodecIndexMask  = 0x7u;
constexpr uint32_t kCodecDataMask   = 0x0FFFu;
constexpr uint32_t kCodecReadIndex  = 5u;
constexpr uint32_t kCodecRegCount   = 6u;

constexpr uint32_t kCodecRateReg    = 5u;
constexpr uint32_t kCodecDoublerBit = 0x80u;

}

void CasioCompanionCodecPort::Init(CerfEmulator& emu, std::function<void(bool)> on_rate_doubler) {
    emu_             = &emu;
    on_rate_doubler_ = std::move(on_rate_doubler);
}

void CasioCompanionCodecPort::PowerOnRegisters() {
    for (uint16_t& v : regs_) v = 0;
    written_ = 0;
    data_    = 0;
}

bool CasioCompanionCodecPort::TryReadWord(uint32_t off, uint32_t& out) const {
    if (off == kOffCodecReady) {
        out = 1u;
        return true;
    }
    if (off != kOffCodecData) return false;
    out = data_;
    return true;
}

bool CasioCompanionCodecPort::TryWriteWord(uint32_t off, uint32_t value) {
    if (off != kOffCodecCmd) return false;
    WriteCommand(value);
    return true;
}

void CasioCompanionCodecPort::WriteCommand(uint32_t value) {
    const uint32_t index = (value >> kCodecIndexShift) & kCodecIndexMask;
    if (value & kCodecWriteBit) {
        if (index >= kCodecRegCount) {
            emu_->Get<Fatal>().Die("Casio companion codec write command 0x%X targets "
                                   "register %u", value, index);
        }
        regs_[index] = static_cast<uint16_t>(value & kCodecDataMask);
        written_ |= static_cast<uint8_t>(1u << index);
        if (index == kCodecRateReg) on_rate_doubler_((value & kCodecDoublerBit) != 0u);
        return;
    }
    if (index != kCodecReadIndex || (written_ & static_cast<uint8_t>(1u << index)) == 0u) {
        emu_->Get<Fatal>().Die("Casio companion codec read command 0x%X targets register %u "
                               "(written mask 0x%02X)", value, index, written_);
    }
    data_ = regs_[index];
}

void CasioCompanionCodecPort::SaveState(StateWriter& w) const {
    for (uint16_t v : regs_) w.Write("codec_regs", v);
    w.Write("codec_written", written_);
    w.Write("codec_data", data_);
}

void CasioCompanionCodecPort::RestoreState(StateReader& r) {
    for (uint16_t& v : regs_) r.Read("codec_regs", v);
    r.Read("codec_written", written_);
    r.Read("codec_data", data_);
}

}
