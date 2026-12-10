#pragma once

#include "../../host/host_pcm_queue.h"
#include "../../host/paced_wave_out.h"

#include <cstdint>

namespace cerfcore {

class CerfEmulator;
class EmulatedMemory;

class CasioCompanionSpeaker {
public:
    void Start(CerfEmulator& emu);
    void Stop();

    void SetFormat(uint32_t hz, uint16_t channels, uint16_t bits);
    void Begin();
    void Finish();
    void Abort();
    void QueueBlock(uint32_t pa, uint32_t length);

private:
    PacedWaveOut    paced_;
    HostPcmQueue    out_;
    EmulatedMemory* mem_ = nullptr;
};

}
