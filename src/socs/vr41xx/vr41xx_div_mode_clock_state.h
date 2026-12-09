#pragma once

#include "vr41xx_clock_state.h"
#include "vr41xx_config_ec.h"
#include "../../execution/guest_cycle_clock.h"

#include <cstdint>

namespace cerfcore {

struct Vr41xxDivModeClkselRow {
    uint16_t clksp;
    uint16_t vtdiv;
    uint16_t vtdiv_modes;
};

struct Vr41xxDivModeClockModel {
    uint64_t               pclock_mult;
    Vr41xxDivModeClkselRow rows[8];
};

inline constexpr uint8_t kVr41xxConfigEcOfVtdiv[8] = {
    kVr41xxEcReserved, kVr41xxEcReserved, 1u, 3u, 4u, 5u, 6u, kVr41xxEcReserved};

constexpr bool Vr41xxDivModeRowsHaveConfigEc(const Vr41xxDivModeClockModel& m) {
    for (const Vr41xxDivModeClkselRow& r : m.rows) {
        if (r.clksp != 0u && (r.vtdiv >= 8u || kVr41xxConfigEcOfVtdiv[r.vtdiv] == kVr41xxEcReserved))
            return false;
    }
    return true;
}

class Vr41xxDivModeClockState : public Vr41xxClockState {
public:
    using Vr41xxClockState::Vr41xxClockState;

    void OnReady() override;

    uint16_t ClkSpeedReg() const;

    GuestCycleClock::Rate ResetRate() const;
    uint64_t              CyclesPerCountTick() const;
    uint64_t              CyclesPerTclkCounterTick() const;
    uint32_t              ConfigEc() const;

protected:
    virtual const Vr41xxDivModeClockModel& Model() const = 0;

    const char* RejectedPending(uint16_t value) const override;
    void        ActiveRestored() override;

private:
    uint16_t VtDivMode() const;
    uint16_t TDivMode() const;

    uint16_t clksp_       = 0;
    uint16_t strap_vtdiv_ = 0;
    uint16_t vtdiv_modes_ = 0;
};

}
