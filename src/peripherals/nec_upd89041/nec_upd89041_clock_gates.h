#pragma once

#include "../casio_companion_clock_gates/casio_companion_clock_gates.h"
#include "nec_upd89041_unit.h"
#include <cerfcore/core/callback_list.h>

#include <cstdint>
#include <utility>

namespace cerfcore {

class NecUpd89041ClockGates : public cerf_nec_upd89041_detail::NecUpd89041Unit<CasioCompanionClockGates> {
public:
    using NecUpd89041Unit::NecUpd89041Unit;

    bool GateOn(uint32_t companion_off) const { return unit_.GateOn(companion_off); }
    void AddChangeListener(CallbackList<>::Callback listener) { listeners_.Add(std::move(listener)); }

protected:
    void Changed() override { listeners_.Call(); }

private:
    CallbackList<> listeners_;
};

}
