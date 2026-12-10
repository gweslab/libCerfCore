#include "casio_companion_audio_timeline.h"

#include <cerfcore/state/state_stream.h>

#include <algorithm>
#include <iterator>

namespace cerfcore {

void CasioCompanionAudioTimeline::Init(GuestCycleClock& clock, GuestCycleClock::Event* event) {
    clock_ = &clock;
    event_ = event;
}

void CasioCompanionAudioTimeline::Reset() {
    clock_->Disarm(event_);
    std::fill(std::begin(blocks_), std::end(blocks_), Block{});
    queued_ = 0u;
}

void CasioCompanionAudioTimeline::Start(uint32_t rate_hz) {
    clock_->Disarm(event_);
    queued_ = 0u;
    frames_.SetRate(clock_->ClockRate(), GuestCycleClock::Rate{rate_hz, 1u});
    frames_.Start(clock_->Cycles());
}

void CasioCompanionAudioTimeline::Abort() {
    clock_->Disarm(event_);
    queued_ = 0u;
}

void CasioCompanionAudioTimeline::Push(uint32_t pa, uint32_t length, uint32_t frame_bytes) {
    const uint64_t start = queued_ != 0u ? blocks_[queued_ - 1u].end
                                         : frames_.TicksAt(clock_->Cycles());
    blocks_[queued_] = Block{pa, length, start + length / frame_bytes};
    ++queued_;
    if (queued_ == 1u) Arm();
}

CasioCompanionAudioTimeline::Block CasioCompanionAudioTimeline::Pop() {
    const Block head = blocks_[0];
    blocks_[0] = blocks_[1];
    --queued_;
    if (queued_ != 0u) Arm();
    return head;
}

void CasioCompanionAudioTimeline::Retime(uint32_t rate_hz, uint32_t old_frame_bytes,
                                         uint32_t new_frame_bytes) {
    const uint64_t now        = clock_->Cycles();
    const uint64_t tick       = frames_.TicksAt(now);
    const uint64_t head_left  = blocks_[0].end > tick ? blocks_[0].end - tick : 0u;
    const uint64_t head_bytes = head_left * old_frame_bytes;
    frames_.Rescale(now, clock_->ClockRate(), GuestCycleClock::Rate{rate_hz, 1u});
    uint64_t end = frames_.TicksAt(now);
    for (uint32_t i = 0; i < queued_; ++i) {
        end += (i == 0u ? head_bytes : blocks_[i].length) / new_frame_bytes;
        blocks_[i].end = end;
    }
    Arm();
}

void CasioCompanionAudioTimeline::OnClockRate(uint32_t rate_hz) {
    frames_.Rescale(clock_->Cycles(), clock_->ClockRate(), GuestCycleClock::Rate{rate_hz, 1u});
    if (queued_ != 0u) Arm();
}

uint32_t CasioCompanionAudioTimeline::Pending(Block out[kMaxQueued], uint32_t frame_bytes) const {
    if (queued_ == 0u) return 0u;
    uint32_t       n           = 0;
    const int64_t  left_frames =
        static_cast<int64_t>(blocks_[0].end - frames_.TicksAt(clock_->Cycles()));
    if (left_frames > 0) {
        const uint32_t left = static_cast<uint32_t>(left_frames) * frame_bytes;
        out[n++] = Block{blocks_[0].pa + blocks_[0].length - left, left, blocks_[0].end};
    }
    for (uint32_t i = 1; i < queued_; ++i) out[n++] = blocks_[i];
    return n;
}

void CasioCompanionAudioTimeline::Arm() {
    clock_->Arm(event_, frames_.CycleOfTick(blocks_[0].end));
}

void CasioCompanionAudioTimeline::SaveState(StateWriter& w, bool streaming) const {
    w.Write("blocks_queued", queued_);
    for (const Block& b : blocks_) {
        w.Write("block_pa", b.pa);
        w.Write("block_length", b.length);
        w.Write("block_end", b.end);
    }
    const RatedTickCount::Position at =
        streaming ? frames_.PositionAt(clock_->Cycles()) : RatedTickCount::Position{};
    w.Write("frame", at.ticks);
    w.Write("frame_phase", at.phase);
    w.Write("frame_phase_den", at.phase_den);
}

void CasioCompanionAudioTimeline::RestoreState(StateReader& r, uint32_t rate_hz) {
    r.Read("blocks_queued", queued_);
    for (Block& b : blocks_) {
        r.Read("block_pa", b.pa);
        r.Read("block_length", b.length);
        r.Read("block_end", b.end);
    }
    RatedTickCount::Position at;
    r.Read("frame", at.ticks);
    r.Read("frame_phase", at.phase);
    r.Read("frame_phase_den", at.phase_den);

    clock_->Disarm(event_);
    if (rate_hz == 0u) return;
    frames_.SetRate(clock_->ClockRate(), GuestCycleClock::Rate{rate_hz, 1u});
    frames_.PlaceAt(clock_->Cycles(), at);
    if (queued_ != 0u) Arm();
}

}
