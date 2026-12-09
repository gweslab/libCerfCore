#include "guest_level_output.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/core/instance_threads.h>
#include <cerfcore/host/audio_outputs.h>
#include <cerfcore/state/state_stream.h>
#include "audio_activity.h"

#include <algorithm>

namespace cerfcore {

int32_t GuestLevelOutput::RectangleMean(uint64_t high, uint64_t period, int32_t level) {
    if (period == 0u) return 0;
    const int64_t p = static_cast<int64_t>(period);
    return static_cast<int32_t>((2 * static_cast<int64_t>(high) - p) * level / p);
}

void GuestLevelOutput::Attach(CerfEmulator& emu, const char* log_tag, GuestCycleClock::Rate tick_rate) {
    window_ = tick_rate.num;
    scale_  = static_cast<uint64_t>(kHostRate) * tick_rate.den;
    paced_.Start(emu.Get<Fatal>(), emu.Get<InstanceThreads>(), emu.TryGet<AudioOutputs>(), log_tag, kHostRate, 1, 16);
    AudioActivity& activity = emu.Get<AudioActivity>();
    activity.NotePresent();
    pcm_.Attach(paced_, activity);
}

void GuestLevelOutput::Stop() { paced_.Stop(); }

void GuestLevelOutput::Begin() {
    filled_ = 0u;
    area_   = 0;
    pcm_.Drop();
    paced_.SetFormat(kHostRate, 1, 16);
    paced_.BeginAudioOut();
}

void GuestLevelOutput::AddLevel(int32_t level, uint64_t ticks) {
    uint64_t left = ticks * scale_;
    while (left != 0u) {
        const uint64_t take = std::min(left, window_ - filled_);
        area_ += static_cast<int64_t>(level) * static_cast<int64_t>(take);
        filled_ += take;
        left -= take;
        if (filled_ == window_) {
            Emit(area_ / static_cast<int64_t>(window_));
            filled_ = 0u;
            area_   = 0;
        }
    }
}

void GuestLevelOutput::AddRectangle(uint64_t origin, uint64_t high, uint64_t period, int32_t level, uint64_t from,
                                    uint64_t to) {
    if (period == 0u) {
        AddLevel(0, to - from);
        return;
    }
    while (from < to) {
        const uint64_t pos     = (from - origin) % period;
        const bool     is_high = pos < high;
        const uint64_t edge    = std::min(from + (is_high ? high - pos : period - pos), to);
        AddLevel(is_high ? level : -level, edge - from);
        from = edge;
    }
}

void GuestLevelOutput::Emit(int64_t sample) {
    pcm_.Append16(static_cast<uint16_t>(static_cast<int16_t>(std::clamp<int64_t>(sample, -32767, 32767))), true);
}

void GuestLevelOutput::Flush() { pcm_.Push(); }

void GuestLevelOutput::Finish() {
    pcm_.Finish();
    filled_ = 0u;
    area_   = 0;
}

void GuestLevelOutput::Resume(bool running) {
    pcm_.Abort();
    if (!running) return;
    paced_.SetFormat(kHostRate, 1, 16);
    paced_.BeginAudioOut();
}

void GuestLevelOutput::Save(StateWriter& w) const {
    w.Write("out_filled", filled_);
    w.Write("out_area", area_);
}

void GuestLevelOutput::Restore(StateReader& r) {
    r.Read("out_filled", filled_);
    r.Read("out_area", area_);
}

}
