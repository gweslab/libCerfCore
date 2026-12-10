#pragma once

#include "../execution/guest_cycle_clock.h"

#include <cstdint>
#include <vector>

namespace cerfcore {

class AudioActivity;
class PacedWaveOut;

inline constexpr GuestCycleClock::Rate kHostPcmFlushRate{100u, 1u};

class HostPcmQueue {
public:
    void Attach(PacedWaveOut& paced, AudioActivity& activity);

    void Append16(uint16_t sample, bool audible);
    void Push();
    void PushBlock(const uint8_t* bytes, uint32_t length);
    void Drop();
    void Finish();
    void Abort();

private:
    void Queue(const uint8_t* bytes, uint32_t length, bool audible);

    PacedWaveOut*        paced_    = nullptr;
    AudioActivity*       activity_ = nullptr;
    std::vector<uint8_t> bytes_;
    bool                 audible_  = false;
};

}
