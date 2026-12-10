#include "sa1111_sac_host_input.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/instance_threads.h>
#include "../../core/board_parts.h"
#include "intel_sa1111_part_id.h"
#include "sa1111_audio_switch.h"
#include "sa1111_l3_codec.h"
#include "../../host/audio_activity.h"
#include "../../execution/guest_cycle_clock.h"

#include <cstring>

namespace cerfcore {

namespace {

constexpr uint16_t kChannels      = 2u;
constexpr uint16_t kBitsPerSample = 16u;
constexpr uint32_t kWordBytes     = 4u;
constexpr size_t   kMicFifoBytes  = 65536u;

}

bool Sa1111SacHostInput::ShouldRegister() {
    return emu_.Get<BoardParts>().Has(PartId::IntelSa1111);
}

void Sa1111SacHostInput::OnReady() {
    switch_ = &emu_.Get<Sa1111AudioSwitch>();
    codec_  = &emu_.Get<Sa1111L3Codec>();
    mic_.Start(emu_.Get<InstanceThreads>(), emu_.TryGet<AudioInputs>(), "Sa1111SacCapture", kMicFifoBytes);
}

void Sa1111SacHostInput::OnShutdown() { mic_.Stop(); }

void Sa1111SacHostInput::SetRate(uint64_t fs_num, uint64_t fs_den) {
    rate_ = static_cast<uint32_t>(GuestCycleClock::Rate{fs_num, fs_den}.RoundedHz());
}

/* SA-1111 Developer's Manual Table 7-30 (printed 7-21): DTL 15:0 left, DTH 31:16 right. */
void Sa1111SacHostInput::Take(uint8_t* dst, uint32_t words) {
    if (rate_ == 0u) {
        std::memset(dst, 0, kWordBytes * words);
        return;
    }
    mic_.Request(rate_, kChannels, kBitsPerSample);
    const bool heard  = mic_.Take(dst, kWordBytes * words) != 0u;
    const bool mic_on = switch_->MicrophoneOn();
    if (!mic_on) std::memset(dst, 0, kWordBytes * words);
    int16_t*   samples   = pcm_.Decode(dst, static_cast<size_t>(words) * kChannels);
    const bool delivered = codec_->ApplyCapture(samples, words, format_);
    pcm_.Encode(dst);
    if (heard && mic_on && delivered) emu_.Get<AudioActivity>().MarkRx();
}

void Sa1111SacHostInput::Clear() { mic_.Clear(); }

REGISTER_SERVICE(Sa1111SacHostInput);

}
