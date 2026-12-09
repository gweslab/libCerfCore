#include "casio_companion_serial_dock_pin.h"

#include <cerfcore/state/state_stream.h>

namespace cerfcore {

CasioCompanionSerialDockPin::Access CasioCompanionSerialDockPin::Read(uint32_t companion_off, uint32_t& out) const {
    if (!Owns(companion_off)) return Access::kNotMine;
    if (companion_off != kBlockOffset) return Access::kRejected;
    out = pin_.Read();
    return Access::kHandled;
}

CasioCompanionSerialDockPin::Access CasioCompanionSerialDockPin::Write(uint32_t companion_off, uint32_t value) {
    if (!Owns(companion_off)) return Access::kNotMine;
    if (companion_off != kBlockOffset || !pin_.Write(value)) return Access::kRejected;
    return Access::kHandled;
}

void CasioCompanionSerialDockPin::SaveState(StateWriter& w) const {
    pin_.SaveState(w, "serial_dock_pin");
    w.Write("serial_dock_level", pin_.Level());
}

void CasioCompanionSerialDockPin::RestoreState(StateReader& r) {
    bool level = true;
    pin_.RestoreState(r, "serial_dock_pin");
    r.Read("serial_dock_level", level);
    pin_.RestoreLevel(level);
}

}
