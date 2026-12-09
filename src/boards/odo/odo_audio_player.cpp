#define NOMINMAX

#include "odo_audio_player.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/core/instance_threads.h>
#include <cerfcore/cpu/emulated_memory.h>
#include "../../host/audio_activity.h"
#include "../../peripherals/philips_ucb1200/ucb1x00_codec.h"

#include <cstdint>

namespace cerfcore {

namespace {

constexpr uint32_t kPlaybackDmaPa = 0x10050810u;

constexpr uint16_t kIoSoundStrPlaybackUnderrun = 1u << 12;
constexpr uint16_t kIoSoundStrPlaybackPageDone = 1u << 13;

constexpr uint16_t kChannels      = 1u;
constexpr uint16_t kBitsPerSample = 16u;

}

REGISTER_SERVICE(OdoAudioPlayer);

void OdoAudioPlayer::OnReady() {
    OdoAudioDmaRing::OnReady();
    out_.Start(emu_.Get<Fatal>(), emu_.Get<InstanceThreads>(), emu_.TryGet<AudioOutputs>(), "OdoAudio",
               kSampleRateHz, kChannels, kBitsPerSample);
    emu_.Get<AudioActivity>().NotePresent();
}

void OdoAudioPlayer::OnShutdown() { out_.Stop(); }

uint32_t OdoAudioPlayer::MmioBase() const { return kPlaybackDmaPa; }

const char* OdoAudioPlayer::PortName() const { return "AUDIO PLAYBACK_DMA"; }

uint16_t OdoAudioPlayer::DoneBit() const { return kIoSoundStrPlaybackPageDone; }

uint16_t OdoAudioPlayer::OverrunBit() const { return kIoSoundStrPlaybackUnderrun; }

void OdoAudioPlayer::OnStreamStart() { out_.BeginAudioOut(); }

void OdoAudioPlayer::OnStreamStop() { out_.FinishAudioOut(); }

void OdoAudioPlayer::OnStreamDrop() { out_.StopAudioOut(); }

void OdoAudioPlayer::OnPageStart(uint32_t page_pa, uint32_t first_sample) {
    const uint32_t offset = first_sample * static_cast<uint32_t>(sizeof(uint16_t));
    emu_.Get<EmulatedMemory>().CopyOut(page_pa + offset, page_ + offset, kPageBytes - offset);
}

void OdoAudioPlayer::OnTransfer(uint32_t, uint32_t from_sample, uint32_t to_sample) {
    const uint32_t count             = to_sample - from_sample;
    uint8_t        bytes[kPageBytes] = {};
    int16_t*       samples = block_.Decode(page_ + from_sample * sizeof(uint16_t), count);
    const bool     audible = emu_.Get<Ucb1x00Codec>().AudioOutput(samples, count);
    block_.Encode(bytes);
    out_.QueueOutput(bytes, count * static_cast<uint32_t>(sizeof(uint16_t)));
    if (audible) emu_.Get<AudioActivity>().MarkTx();
}

}
