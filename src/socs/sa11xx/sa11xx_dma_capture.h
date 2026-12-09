#pragma once

#define NOMINMAX

#include <cerfcore/core/service.h>
#include "../../host/pcm16_block.h"
#include "../../host/wave_in_fifo.h"
#include "sa11xx_audio_config.h"
#include "sa11xx_dma_clients.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cerfcore {

class Sa11xxDmaCapture : public Service, public Sa11xxDmaReceiveSource {
public:
    using Service::Service;

    void OnReady() override;
    void OnShutdown() override;

    bool FillReceived(uint32_t ddar, uint32_t pa, uint32_t bytes,
                      GuestCycleClock::Rate word_rate) override;
    void OnReceiveRestored() override;

protected:
    virtual Sa11xxAudioConfig AudioConfig() const = 0;
    virtual void              ConvertInput(int16_t*, size_t) {}

private:
    Sa11xxAudioConfig    cfg_{};
    WaveInFifo           mic_;
    std::vector<uint8_t> data_;
    Pcm16Block           pcm_;
};

}
