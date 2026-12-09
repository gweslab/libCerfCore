#pragma once

#include "odo_audio_dma_ring.h"
#include "../../host/paced_wave_out.h"
#include "../../host/pcm16_block.h"

#include <cstdint>

namespace cerfcore {

class OdoAudioPlayer : public OdoAudioDmaRing {
public:
    using OdoAudioDmaRing::OdoAudioDmaRing;

    void OnReady() override;
    void OnShutdown() override;

    uint32_t MmioBase() const override;

protected:
    const char* PortName() const override;
    uint16_t    DoneBit() const override;
    uint16_t    OverrunBit() const override;
    void        OnStreamStart() override;
    void        OnStreamStop() override;
    void        OnStreamDrop() override;
    void        OnPageStart(uint32_t page_pa, uint32_t first_sample) override;
    void        OnTransfer(uint32_t page_pa, uint32_t from_sample, uint32_t to_sample) override;

private:
    PacedWaveOut out_;
    uint8_t      page_[kPageBytes] = {};
    Pcm16Block   block_;
};

}
