#include "casio_companion_a0c4_registers.h"

#include <cerfcore/state/state_stream.h>

namespace cerfcore {

namespace {

constexpr uint32_t kOffResetControl  = 0xA0C4u;
constexpr uint32_t kOffResetTrigger  = 0xA0C8u;
constexpr uint32_t kOffA0cc          = 0xA0CCu;
constexpr uint32_t kResetControlBoot = 0x3u;
constexpr uint32_t kResetControlArm  = 0x7u;
constexpr uint32_t kResetTriggerFire = 0xAu;
constexpr uint32_t kA0ccWritable     = 0x3u;
constexpr uint32_t kOffA0d4          = 0xA0D4u;
constexpr uint32_t kA0d4Writable     = 0x3u;
constexpr uint32_t kA0d4BackupCell   = 0x2u;

}

bool CasioCompanionA0c4Registers::BackupCellSelected() const { return (reg_a0d4_ & kA0d4BackupCell) != 0u; }

void CasioCompanionA0c4Registers::PowerOn() {
    reset_control_ = 0u;
    reg_a0cc_      = 0u;
    reg_a0d4_      = 0u;
    reset_armed_   = false;
}

CasioCompanionA0c4Registers::Access CasioCompanionA0c4Registers::Read(uint32_t companion_off, uint32_t& out) const {
    if (!Owns(companion_off)) return Access::kNotMine;
    if (companion_off != kOffA0d4) return Access::kRejected;
    out = reg_a0d4_;
    return Access::kHandled;
}

CasioCompanionA0c4Registers::Access CasioCompanionA0c4Registers::Write(uint32_t companion_off, uint32_t value) {
    if (!Owns(companion_off)) return Access::kNotMine;
    switch (companion_off) {
        case kOffResetControl:
            if (value != kResetControlBoot && value != kResetControlArm) return Access::kRejected;
            reset_control_ = value;
            reset_armed_   = value == kResetControlArm;
            return Access::kHandled;
        case kOffResetTrigger:
            if (!reset_armed_ || value != kResetTriggerFire) return Access::kRejected;
            reset_armed_ = false;
            return Access::kWarmReset;
        case kOffA0cc:
            if ((value & ~kA0ccWritable) != 0u) return Access::kRejected;
            reg_a0cc_ = value;
            return Access::kHandled;
        case kOffA0d4:
            if ((value & ~kA0d4Writable) != 0u) return Access::kRejected;
            reg_a0d4_ = value;
            return Access::kHandled;
        default: return Access::kRejected;
    }
}

void CasioCompanionA0c4Registers::SaveState(StateWriter& w) const {
    w.Write("reset_control", reset_control_);
    w.Write("reg_a0cc", reg_a0cc_);
    w.Write("reg_a0d4", reg_a0d4_);
    w.Write("reset_armed", static_cast<uint8_t>(reset_armed_ ? 1u : 0u));
}

void CasioCompanionA0c4Registers::RestoreState(StateReader& r) {
    r.Read("reset_control", reset_control_);
    r.Read("reg_a0cc", reg_a0cc_);
    r.Read("reg_a0d4", reg_a0d4_);
    uint8_t armed = 0u;
    r.Read("reset_armed", armed);
    reset_armed_ = armed != 0u;
}

}
