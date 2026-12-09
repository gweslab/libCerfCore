#pragma once

#include "../../execution/guest_cycle_clock.h"
#include "../../socs/rated_tick_count.h"

#include <cstdint>

namespace cerfcore {

class CerfEmulator;
class StateWriter;
class StateReader;

class CasioCompanionAudioTimeline {
public:
    struct Block {
        uint32_t pa     = 0;
        uint32_t length = 0;
        uint64_t end    = 0;
    };

    static constexpr uint32_t kMaxQueued = 2;

    explicit CasioCompanionAudioTimeline(CerfEmulator& emu) : frames_(emu) {}

    void Init(GuestCycleClock& clock, GuestCycleClock::Event* event);

    void  Reset();
    void  Start(uint32_t rate_hz);
    void  Abort();
    void  Push(uint32_t pa, uint32_t length, uint32_t frame_bytes);
    Block Pop();
    void  Retime(uint32_t rate_hz, uint32_t old_frame_bytes, uint32_t new_frame_bytes);
    void  OnClockRate(uint32_t rate_hz);

    uint32_t Queued() const { return queued_; }
    uint32_t Pending(Block out[kMaxQueued], uint32_t frame_bytes) const;

    void SaveState(StateWriter& w, bool streaming) const;
    void RestoreState(StateReader& r, uint32_t rate_hz);

private:
    void Arm();

    GuestCycleClock*        clock_ = nullptr;
    GuestCycleClock::Event* event_ = nullptr;
    RatedTickCount          frames_;
    Block                   blocks_[kMaxQueued] = {};
    uint32_t                queued_ = 0;
};

}
