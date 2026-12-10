#include "sh77xx_dac_speaker.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/state/hibernation.h>
#include "../socs/sh77xx/sh77xx_dac.h"

namespace cerfcore {

namespace {

constexpr GuestCycleClock::Rate kRenderRate{44100u, 1u};
constexpr int                   kDacMidpoint = 0x80;
constexpr int                   kDacToPcm16  = 256;

}

void Sh77xxDacSpeaker::OnReady() {
    dac_ = &emu_.Get<Sh77xxDac>();
    player_.Start("Sh77xxDacSpeaker", kRenderRate,
                  [this](GuestLevelOutput& out, uint64_t from, uint64_t to) { out.AddLevel(level_, to - from); });
    dac_->AddOutputListener([this] { Update(); });
    dac_->AddRestoreListener([this] { player_.EndStream(); });
    AddSpeakerSwitchListener([this] { Update(); });
    emu_.Get<Hibernation>().RegisterPostRestoreListener([this] { Update(); });
}

void Sh77xxDacSpeaker::OnShutdown() { player_.Stop(); }

void Sh77xxDacSpeaker::Update() {
    player_.Render();
    const Sh77xxDac::Output out = dac_->ChannelOutput(DacChannel());
    level_                      = (static_cast<int>(out.value) - kDacMidpoint) * kDacToPcm16;
    player_.SetAudible(out.enabled && SpeakerOn());
}

}
