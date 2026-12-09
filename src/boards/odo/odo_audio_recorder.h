#pragma once

#include "odo_audio_dma_ring.h"
#include "../../host/pcm16_block.h"
#include "../../host/wave_in_fifo.h"

#include <cstdint>

namespace cerfcore {

class OdoAudioRecorder : public OdoAudioDmaRing {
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
    void        OnTransfer(uint32_t page_pa, uint32_t from_sample, uint32_t to_sample) override;

private:
    WaveInFifo mic_;
    Pcm16Block block_;
};

}
