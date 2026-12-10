#pragma once

#include "../execution/guest_cycle_clock.h"
#include "../socs/guest_sample_clock.h"
#include "../socs/rated_tick_count.h"
#include "guest_level_output.h"

#include <cstdint>
#include <functional>

namespace cerfcore {

class CerfEmulator;

class GuestLevelPlayer {
public:
    using Source = std::function<void(GuestLevelOutput& out, uint64_t from, uint64_t to)>;

    explicit GuestLevelPlayer(CerfEmulator& emu) : emu_(emu), ticks_(emu), flush_(emu) {}

    void Start(const char* log_tag, GuestCycleClock::Rate tick_rate, Source source);
    void Stop();

    void Render();
    void SetAudible(bool audible);
    void EndStream();

private:
    void Flush();

    CerfEmulator&         emu_;
    GuestCycleClock*      clock_ = nullptr;
    GuestLevelOutput      out_;
    RatedTickCount        ticks_;
    GuestSampleClock      flush_;
    GuestCycleClock::Rate tick_rate_{};
    Source                source_;
    uint64_t              cursor_  = 0u;
    bool                  audible_ = false;
};

}
