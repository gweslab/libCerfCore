#pragma once

#include "../casio_companion_pwm/casio_companion_pwm.h"
#include "nec_upd89041_unit.h"
#include <cerfcore/core/callback_list.h>

#include <cstdint>
#include <utility>

namespace cerfcore {

class NecUpd89041ClockGates;

class NecUpd89041Blg
    : public cerf_nec_upd89041_detail::NecUpd89041Unit<CasioCompanionPwm, cerf_nec_upd89041_detail::UnitWidth::kHalfAndWord> {
public:
    static constexpr uint32_t kCountClockHz = 1411200u;

    explicit NecUpd89041Blg(CerfEmulator& emu) : NecUpd89041Unit(emu, CasioCompanionPwm::Channels::kThree) {}

    void OnReady() override;
    void RestoreState(StateReader& r) override;
    void PostRestore() override { outputs_.Call(); }

    CasioCompanionPwm::Output BuzzerOutput() const;

    void AddOutputListener(CallbackList<>::Callback listener) { outputs_.Add(std::move(listener)); }
    void AddRestoreListener(CallbackList<>::Callback listener) { restores_.Add(std::move(listener)); }

protected:
    void Changed() override { outputs_.Call(); }

private:
    NecUpd89041ClockGates* gates_ = nullptr;
    CallbackList<>         outputs_;
    CallbackList<>         restores_;
};

}
