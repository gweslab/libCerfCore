#define NOMINMAX

#include "odo_audio_recorder.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/instance_threads.h>
#include <cerfcore/cpu/emulated_memory.h>
#include "../../host/audio_activity.h"
#include "../../peripherals/philips_ucb1200/ucb1x00_codec.h"

#include <cstddef>
#include <cstdint>

namespace cerfcore {

namespace {

constexpr uint32_t kRecordDmaPa = 0x10040810u;

constexpr uint16_t kIoSoundStrRecordOverrun  = 1u << 14;
constexpr uint16_t kIoSoundStrRecordPageDone = 1u << 15;

constexpr uint16_t kChannels      = 1u;
constexpr uint16_t kBitsPerSample = 16u;
constexpr size_t   kMicFifoBytes  = 65536u;

}

REGISTER_SERVICE(OdoAudioRecorder);

void OdoAudioRecorder::OnReady() {
    OdoAudioDmaRing::OnReady();
    mic_.Start(emu_.Get<InstanceThreads>(), emu_.TryGet<AudioInputs>(), "OdoAudioIn", kMicFifoBytes);
}

void OdoAudioRecorder::OnShutdown() { mic_.Stop(); }

uint32_t OdoAudioRecorder::MmioBase() const { return kRecordDmaPa; }

const char* OdoAudioRecorder::PortName() const { return "AUDIO RECORD_DMA"; }

uint16_t OdoAudioRecorder::DoneBit() const { return kIoSoundStrRecordPageDone; }

uint16_t OdoAudioRecorder::OverrunBit() const { return kIoSoundStrRecordOverrun; }

void OdoAudioRecorder::OnStreamStart() {
    mic_.Clear();
    mic_.Request(kSampleRateHz, kChannels, kBitsPerSample);
}

void OdoAudioRecorder::OnStreamStop() { mic_.Clear(); }

void OdoAudioRecorder::OnStreamDrop() { mic_.Clear(); }

void OdoAudioRecorder::OnTransfer(uint32_t page_pa, uint32_t from_sample, uint32_t to_sample) {
    const uint32_t count = to_sample - from_sample;
    uint8_t        pcm[kPageBytes] = {};
    if (mic_.Take(pcm, count * sizeof(uint16_t)) != 0u) emu_.Get<AudioActivity>().MarkRx();
    emu_.Get<Ucb1x00Codec>().InputSlots(Ucb1x00Codec::Path::Audio, block_.Decode(pcm, count), count, true);
    block_.Encode(pcm);
    emu_.Get<EmulatedMemory>().CopyIn(page_pa + from_sample * static_cast<uint32_t>(sizeof(uint16_t)),
                                      pcm, count * static_cast<uint32_t>(sizeof(uint16_t)));
}

}
