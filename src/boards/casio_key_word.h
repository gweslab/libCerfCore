#pragma once

#include <cerfcore/core/callback_list.h>
#include <cerfcore/core/service.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>

namespace cerfcore {

class CasioKeyWord : public Service {
public:
    using Service::Service;

    static constexpr uint16_t kPowerButton = 0x8000u;

    bool ShouldRegister() override;
    void OnReady() override;

    void     SetHeld(uint16_t bits, bool down);
    uint16_t Held() const { return held_.load(std::memory_order_acquire); }
    void     RegisterPressListener(std::function<void(uint16_t pressed)> fn);
    void     SetLaunchWake(bool asserted);

private:
    void ReleaseAll();
    void PublishPowerLine();

    std::atomic<uint16_t>  held_{0};
    std::mutex             power_mtx_;
    bool                   launch_wake_ = false;
    bool                   power_line_  = false;
    CallbackList<uint16_t> press_listeners_;
};

}
