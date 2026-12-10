#pragma once

#include <cerfcore/core/service.h>
#include "../../host/wave_in_fifo.h"

#include <cstdint>
#include <deque>

namespace cerfcore {

class Pr31x00SibCodec;

class Pr31x00SibCapture : public Service {
public:
    using Service::Service;

    bool ShouldRegister() override;
    void OnReady() override;
    void OnShutdown() override;

    void     Request(uint32_t hz, uint16_t channels);
    void     Clear();
    uint32_t Received(uint64_t rx_tick, bool sixteen_bit);
    uint32_t Ahead(uint64_t tick, uint64_t rx_tick, bool sixteen_bit);
    uint32_t TelecomReceived(bool sixteen_bit);

private:
    struct HostGroup {
        int16_t samples[4]  = {};
        bool    sixteen_bit = false;
    };

    HostGroup TakeHostGroup(bool sixteen_bit);
    uint32_t  Deliver(HostGroup group, bool received);
    static uint32_t Pack(const HostGroup& group);

    Pr31x00SibCodec*      codec_ = nullptr;
    WaveInFifo            mic_;
    std::deque<HostGroup> ahead_;
    uint64_t              ahead_tick_ = 0;
};

}
