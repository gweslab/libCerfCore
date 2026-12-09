#include "guest_level_player.h"

#include <cerfcore/core/cerf_emulator.h>

#include <utility>

namespace cerfcore {

void GuestLevelPlayer::Start(const char* log_tag, GuestCycleClock::Rate tick_rate, Source source) {
    clock_     = &emu_.Get<GuestCycleClock>();
    tick_rate_ = tick_rate;
    source_    = std::move(source);
    out_.Attach(emu_, log_tag, tick_rate);
    ticks_.SetRate(clock_->ClockRate(), tick_rate_);
    clock_->RegisterRateListener([this] { ticks_.Rescale(clock_->Cycles(), clock_->ClockRate(), tick_rate_); });
    flush_.Attach([this] { Flush(); });
}

void GuestLevelPlayer::Stop() { out_.Stop(); }

void GuestLevelPlayer::Render() {
    if (!audible_) return;
    const uint64_t now = ticks_.TicksAt(clock_->Cycles());
    if (now <= cursor_) return;
    source_(out_, cursor_, now);
    cursor_ = now;
}

void GuestLevelPlayer::SetAudible(bool audible) {
    Render();
    if (audible == audible_) return;
    audible_ = audible;
    if (audible) {
        ticks_.Start(clock_->Cycles());
        cursor_ = 0u;
        out_.Begin();
        flush_.Start(kHostPcmFlushRate);
        return;
    }
    flush_.Stop();
    out_.Finish();
}

void GuestLevelPlayer::EndStream() {
    flush_.Stop();
    out_.Resume(false);
    audible_ = false;
}

void GuestLevelPlayer::Flush() {
    Render();
    out_.Flush();
}

}
