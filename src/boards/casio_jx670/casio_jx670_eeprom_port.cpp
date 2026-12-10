#include "casio_jx670_eeprom_port.h"

#include "../../peripherals/eeprom_93cxx/eeprom_93cxx.h"
#include <cerfcore/state/state_stream.h>

namespace cerfcore {

namespace {

constexpr uint32_t kOffCsA100     = 0xA100u;
constexpr uint32_t kOffClkA104    = 0xA104u;
constexpr uint32_t kOffDiA108     = 0xA108u;
constexpr uint32_t kOffDoA10C     = 0xA10Cu;
constexpr uint32_t kOffCtrlA110   = 0xA110u;
constexpr uint32_t kOffCaptureA114 = 0xA114u;
constexpr uint32_t kCtrlA110Bits  = 0x3u;
constexpr uint32_t kCaptureEnable = 0x1u;

}

bool CasioJx670EepromPort::TryReadWord(uint32_t off, uint32_t& out) {
    switch (off) {
        case kOffDoA10C:
            if (!chip_->DoDriven()) return false;
            out = chip_->Do() ? 1u : 0u;
            return true;
        case kOffCtrlA110:    out = ctrl_a110_; return true;
        case kOffCaptureA114: out = capture_;   return true;
        default: return false;
    }
}

bool CasioJx670EepromPort::TryWriteWord(uint32_t off, uint32_t value) {
    if (off == kOffCtrlA110) {
        if ((value & ~kCtrlA110Bits) != 0u) return false;
        ctrl_a110_ = value;
        return true;
    }
    if (off != kOffCsA100 && off != kOffClkA104 && off != kOffDiA108) return false;
    if (value > 1u) return false;
    const bool level = value != 0u;
    if (off == kOffCsA100) {
        chip_->SetCs(level);
    } else if (off == kOffDiA108) {
        chip_->SetDi(level);
    } else {
        const bool falling = !level && chip_->Clk();
        chip_->SetClk(level);
        if (falling && (ctrl_a110_ & kCaptureEnable) != 0u) {
            if (!chip_->DoDriven()) return false;
            capture_ = static_cast<uint16_t>((capture_ << 1) | (chip_->Do() ? 1u : 0u));
        }
    }
    return true;
}

void CasioJx670EepromPort::PowerOnRegisters() {
    ctrl_a110_ = 0u;
    capture_   = 0u;
    chip_->SetCs(false);
    chip_->SetClk(false);
    chip_->SetDi(false);
}

void CasioJx670EepromPort::SaveState(StateWriter& w) const {
    w.Write("ctrl_a110", ctrl_a110_);
    w.Write("eeprom_capture", capture_);
    chip_->SaveState(w);
}

void CasioJx670EepromPort::RestoreState(StateReader& r) {
    r.Read("ctrl_a110", ctrl_a110_);
    r.Read("eeprom_capture", capture_);
    chip_->RestoreState(r);
}

}
