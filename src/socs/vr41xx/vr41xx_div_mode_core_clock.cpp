#include "../../cpu/mips/mips_core_clock.h"

#include <cerfcore/core/cerf_emulator.h>
#include "vr41xx_div_mode_clock_state.h"

namespace cerfcore {

namespace {

class Vr41xxDivModeCoreClock : public MipsCoreClock {
public:
    using MipsCoreClock::MipsCoreClock;

    bool ShouldRegister() override { return emu_.TryGet<Vr41xxDivModeClockState>() != nullptr; }

    void OnReady() override { state_ = &emu_.Get<Vr41xxDivModeClockState>(); }

    GuestCycleClock::Rate ResetRate() const override { return state_->ResetRate(); }
    uint64_t CyclesPerCountTick() const override { return state_->CyclesPerCountTick(); }
    uint64_t CyclesPerTclkCounterTick() const override { return state_->CyclesPerTclkCounterTick(); }
    uint32_t ConfigEc() const override { return state_->ConfigEc(); }

private:
    const Vr41xxDivModeClockState* state_ = nullptr;
};

}

REGISTER_SERVICE_AS(Vr41xxDivModeCoreClock, MipsCoreClock);

}
