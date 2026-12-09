#include "casio_companion_siu_control.h"

#include <cerfcore/state/state_stream.h>

namespace cerfcore {

namespace {

constexpr uint32_t kOffControl   = 0x8600u;
constexpr uint8_t  kControlBits  = 0x81u;
constexpr uint8_t  kControlReset = 0x80u;

}

CasioCompanionSiuControl::Access CasioCompanionSiuControl::Read(uint32_t companion_off, uint32_t& out) const {
    if (!Owns(companion_off)) return Access::kNotMine;
    if (companion_off != kOffControl) return Access::kRejected;
    out = value_;
    return Access::kHandled;
}

CasioCompanionSiuControl::Access CasioCompanionSiuControl::Write(uint32_t companion_off, uint8_t value) {
    if (!Owns(companion_off)) return Access::kNotMine;
    if (companion_off != kOffControl || (value & ~kControlBits) != 0u) return Access::kRejected;
    value_ = value;
    return (value & kControlReset) != 0u ? Access::kReset : Access::kHandled;
}

void CasioCompanionSiuControl::SaveState(StateWriter& w) const { w.Write("siu_control", value_); }

void CasioCompanionSiuControl::RestoreState(StateReader& r) { r.Read("siu_control", value_); }

}
