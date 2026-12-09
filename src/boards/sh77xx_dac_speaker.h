#pragma once

#include <cerfcore/core/service.h>
#include "../host/guest_level_player.h"

#include <cstdint>
#include <functional>

namespace cerfcore {

class Sh77xxDac;

class Sh77xxDacSpeaker : public Service {
public:
    using Service::Service;

    void OnReady() override;
    void OnShutdown() override;

protected:
    virtual uint32_t DacChannel() const                                     = 0;
    virtual bool     SpeakerOn() const                                      = 0;
    virtual void     AddSpeakerSwitchListener(std::function<void()> listener) = 0;

private:
    void Update();

    Sh77xxDac*       dac_ = nullptr;
    GuestLevelPlayer player_{emu_};
    int32_t          level_ = 0;
};

}
