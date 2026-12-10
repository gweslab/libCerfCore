#include "casio_companion_capture.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/instance_threads.h>
#include <cerfcore/cpu/emulated_memory.h>
#include "../../host/audio_activity.h"

#include <vector>

namespace cerfcore {

namespace {

constexpr uint8_t  kNoCapturedSample = 0u;
constexpr size_t   kMicFifoBytes     = 65536u;
constexpr uint16_t kChannels         = 1u;
constexpr uint16_t kBitsPerSample    = 16u;
constexpr uint32_t kSampleBytes      = kBitsPerSample / 8u;

}

void CasioCompanionCapture::Start(CerfEmulator& emu, bool microphone) {
    mem_        = &emu.Get<EmulatedMemory>();
    activity_   = &emu.Get<AudioActivity>();
    microphone_ = microphone;
    if (microphone_) mic_.Start(emu.Get<InstanceThreads>(), emu.TryGet<AudioInputs>(), "CasioCapture", kMicFifoBytes);
}

void CasioCompanionCapture::Stop() {
    if (microphone_) mic_.Stop();
}

void CasioCompanionCapture::Request(uint32_t rate_hz) {
    if (microphone_) mic_.Request(rate_hz, kChannels, kBitsPerSample);
}

void CasioCompanionCapture::Clear() {
    if (microphone_) mic_.Clear();
}

void CasioCompanionCapture::WriteBlock(uint32_t pa, uint32_t length) {
    std::vector<uint8_t> block(length, kNoCapturedSample);
    const bool heard =
        microphone_ && mic_.TakeIntoSlots(block.data(), length / kFrameBytes, kSampleBytes, kFrameBytes) != 0u;
    mem_->CopyIn(pa, block.data(), length);
    if (heard) activity_->MarkRx();
}

}
