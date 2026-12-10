#pragma once

#include "../../host/wave_in_fifo.h"

#include <cstdint>

namespace cerfcore {

class AudioActivity;
class CerfEmulator;
class EmulatedMemory;

class CasioCompanionCapture {
public:
    static constexpr uint32_t kFrameBytes = 4u;

    void Start(CerfEmulator& emu, bool microphone);
    void Stop();

    void Request(uint32_t rate_hz);
    void Clear();
    void WriteBlock(uint32_t pa, uint32_t length);

private:
    WaveInFifo      mic_;
    EmulatedMemory* mem_        = nullptr;
    AudioActivity*  activity_   = nullptr;
    bool            microphone_ = false;
};

}
