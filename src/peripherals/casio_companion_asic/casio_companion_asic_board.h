#pragma once

#include <cerfcore/core/callback_list.h>
#include <cerfcore/core/service.h>

#include <cstdint>
#include <functional>
#include <optional>
#include <utility>

namespace cerfcore {

class CasioCompanionAsicBoard : public Service {
public:
    using Service::Service;

    virtual uint16_t StrapPins() const = 0;
    virtual uint16_t VdetLines() const = 0;

    virtual std::optional<uint16_t> Status16() const = 0;
    virtual std::optional<uint16_t> Status18() const = 0;

    virtual int                CardIreqGiuPin() const         = 0;
    virtual int                CardStatusChangeGiuPin() const = 0;
    virtual std::optional<int> CardDetectGiuPin() const       = 0;

    virtual uint16_t LaunchButtonsHeld() const          = 0;
    virtual void     DriveLaunchWake(bool asserted)     = 0;

    void RegisterLaunchButtonsListener(std::function<void()> fn) { launch_listeners_.Add(std::move(fn)); }
    void LaunchButtonsChanged() { launch_listeners_.Call(); }

private:
    CallbackList<> launch_listeners_;
};

}
