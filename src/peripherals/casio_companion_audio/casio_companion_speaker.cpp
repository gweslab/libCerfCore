#include "casio_companion_speaker.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/core/instance_threads.h>
#include <cerfcore/cpu/emulated_memory.h>
#include "../../host/audio_activity.h"

#include <vector>

namespace cerfcore {

void CasioCompanionSpeaker::Start(CerfEmulator& emu) {
    mem_                    = &emu.Get<EmulatedMemory>();
    AudioActivity& activity = emu.Get<AudioActivity>();
    paced_.Start(emu.Get<Fatal>(), emu.Get<InstanceThreads>(), emu.TryGet<AudioOutputs>(), "CasioAudio", 0, 0, 0);
    activity.NotePresent();
    out_.Attach(paced_, activity);
}

void CasioCompanionSpeaker::Stop() { paced_.Stop(); }

void CasioCompanionSpeaker::SetFormat(uint32_t hz, uint16_t channels, uint16_t bits) {
    paced_.SetFormat(hz, channels, bits);
}

void CasioCompanionSpeaker::Begin() { paced_.BeginAudioOut(); }
void CasioCompanionSpeaker::Finish() { paced_.FinishAudioOut(); }
void CasioCompanionSpeaker::Abort() { paced_.StopAudioOut(); }

void CasioCompanionSpeaker::QueueBlock(uint32_t pa, uint32_t length) {
    std::vector<uint8_t> block(length);
    mem_->CopyOut(pa, block.data(), length);
    out_.PushBlock(block.data(), length);
}

}
