#pragma once

#include <cerfcore/core/callback_list.h>
#include <cerfcore/core/service.h>

#include <atomic>
#include <functional>

namespace cerfcore {

class StateReader;
class StateWriter;

class NecUpd89041KjReset : public Service {
public:
    using Service::Service;

    bool ShouldRegister() override;
    void OnReady() override;

    void RegisterListener(std::function<void()> fn) { listeners_.Add(std::move(fn)); }
    void Deliver();

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

private:
    CallbackList<>    listeners_;
    std::atomic<bool> pending_{false};
};

}
