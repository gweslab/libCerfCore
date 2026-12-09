#define NOMINMAX

#include "sa11xx_dma_audio_player.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/core/instance_threads.h>
#include <cerfcore/cpu/emulated_memory.h>
#include "../../host/audio_activity.h"
#include "sa11xx_dma.h"

#include <cstddef>

namespace cerfcore {

void Sa11xxDmaAudioPlayer::OnReady() {
    cfg_ = AudioConfig();
    out_.Start(emu_.Get<Fatal>(), emu_.Get<InstanceThreads>(), emu_.TryGet<AudioOutputs>(), cfg_.log_tag, 0u, cfg_.channels, cfg_.bits_per_sample);
    emu_.Get<Sa11xxDma>().RegisterTransmitObserver(this);
    emu_.Get<AudioActivity>().NotePresent();
}

void Sa11xxDmaAudioPlayer::OnShutdown() { out_.Stop(); }

void Sa11xxDmaAudioPlayer::OnTransmitBlock(uint32_t ddar, uint32_t pa, uint32_t bytes,
                                           GuestCycleClock::Rate word_rate) {
    if (!Matches(ddar)) return;
    block_.resize(bytes);
    emu_.Get<EmulatedMemory>().CopyOut(pa, block_.data(), bytes);
    QueueBlock(word_rate);
}

void Sa11xxDmaAudioPlayer::OnTransmitData(uint32_t ddar, const uint8_t* data, uint32_t bytes,
                                          GuestCycleClock::Rate word_rate) {
    if (!Matches(ddar)) return;
    block_.assign(data, data + bytes);
    QueueBlock(word_rate);
}

void Sa11xxDmaAudioPlayer::QueueBlock(GuestCycleClock::Rate word_rate) {
    const uint32_t rate = static_cast<uint32_t>(word_rate.Scaled(1u, cfg_.channels).RoundedHz());
    if (rate != rate_) {
        rate_ = rate;
        out_.SetFormat(rate, cfg_.channels, cfg_.bits_per_sample);
    }
    if (!active_) {
        out_.BeginAudioOut();
        active_ = true;
    }
    int16_t* samples = pcm_.Decode(block_.data(), block_.size() / sizeof(int16_t));
    if (ConvertOutput(samples, pcm_.Count())) emu_.Get<AudioActivity>().MarkTx();
    pcm_.Encode(block_.data());
    out_.QueueOutput(block_.data(), static_cast<uint32_t>(block_.size()));
}

void Sa11xxDmaAudioPlayer::OnTransmitStop(uint32_t ddar) {
    if (!Matches(ddar) || !active_) return;
    out_.FinishAudioOut();
    active_ = false;
}

void Sa11xxDmaAudioPlayer::OnTransmitRestored() {
    out_.StopAudioOut();
    active_ = false;
    rate_   = 0u;
}

}
