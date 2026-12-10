#include "../../socs/vr41xx/vr41xx_audio_switch.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include "casio_jx530_audio.h"
#include "casio_jx530_family_id.h"

#include <utility>

namespace cerfcore {

namespace {

constexpr Vr41xxAudioPin kSpeakerPins[] = {{39, PinDrive::kHigh}};

class CasioJx530AudioSwitch : public Vr41xxGpioAudioSwitch {
public:
    using Vr41xxGpioAudioSwitch::Vr41xxGpioAudioSwitch;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJx530;
    }

    bool SpeakerOn() override {
        return Vr41xxGpioAudioSwitch::SpeakerOn() && emu_.Get<CasioJx530Audio>().SpeakerPathOn();
    }

    bool MicOn() override { return PinAt(37, PinDrive::kLow); }

    void RegisterChangeListener(std::function<void()> fn) override {
        emu_.Get<CasioJx530Audio>().RegisterControlListener(fn);
        Vr41xxGpioAudioSwitch::RegisterChangeListener(std::move(fn));
    }

protected:
    std::span<const Vr41xxAudioPin> SpeakerPins() const override { return kSpeakerPins; }
};

}

REGISTER_SERVICE_AS(CasioJx530AudioSwitch, Vr41xxAudioSwitch);

}
