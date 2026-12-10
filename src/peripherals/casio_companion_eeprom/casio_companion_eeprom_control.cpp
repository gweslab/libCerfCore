#include "casio_companion_eeprom_control.h"

#include <cerfcore/state/state_stream.h>

namespace cerfcore {

namespace {

constexpr uint32_t kOffControl  = 0xA118u;
constexpr uint32_t kOffWord11C  = 0xA11Cu;
constexpr uint32_t kControlBits = 0x1u;

}

CasioCompanionEepromControl::Access CasioCompanionEepromControl::Read(uint32_t companion_off, uint32_t& out) const {
    if (!Owns(companion_off)) return Access::kNotMine;
    if (companion_off != kOffControl) return Access::kRejected;
    out = control_;
    return Access::kHandled;
}

CasioCompanionEepromControl::Access CasioCompanionEepromControl::Write(uint32_t companion_off, uint32_t value) {
    if (!Owns(companion_off)) return Access::kNotMine;
    switch (companion_off) {
        case kOffControl:
            if ((value & ~kControlBits) != 0u) return Access::kRejected;
            control_ = value;
            return Access::kHandled;
        case kOffWord11C:
            return value == 0u ? Access::kHandled : Access::kRejected;
        default:
            return Access::kRejected;
    }
}

void CasioCompanionEepromControl::SaveState(StateWriter& w) const { w.Write("eeprom_control", control_); }

void CasioCompanionEepromControl::RestoreState(StateReader& r) { r.Read("eeprom_control", control_); }

}
