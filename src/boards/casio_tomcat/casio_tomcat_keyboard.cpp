#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/host/keyboard_input.h>
#include <cerfcore/host/keyboard_map.h>
#include <cerfcore/host/keyboard_router.h>
#include <cerfcore/state/hibernation.h>
#include "../../peripherals/casio_companion_asic/casio_companion_asic_board.h"
#include "../../socs/vr41xx/vr41xx_giu.h"
#include <cerfcore/boards/board_context.h>
#include "casio_tomcat_family_id.h"

#include <cstdint>
#include <string>

namespace cerfcore {

namespace {

/* casio_cassiopeia_e55 keybddr.dll sub_14E37C4 @0x14E37C4 folds GIUPIODH D13/D15/D14 and
   GIUPIODL D14 into scan lanes 9-12 and inverts them with ^0x1E00. */
constexpr int kKeypadPins[] = {6, 7, 8, 9, 10, 11, 12, 13, 14, 29, 30, 31};

class CasioTomcatKeyboard : public KeyboardInput {
public:
    using KeyboardInput::KeyboardInput;

    bool ShouldRegister() override {
        auto* bd = emu_.TryGet<BoardContext>();
        return bd && bd->GetBoardFamilyId() == BoardFamilyId::CasioTomcat;
    }

    void OnReady() override {
        ReleaseAll();
        emu_.Get<Hibernation>().RegisterPostRestoreListener([this] { ReleaseAll(); });
        emu_.Get<KeyboardRouter>().Register(this);
    }

    static constexpr char kSourceName[] = "Cassiopeia buttons";
    std::string SourceName() const override { return kSourceName; }

    /* casio_cassiopeia_e55 keybddr.dll sub_14E37C4 @0x14E37C4 inverts scan lanes 1-8 with
       ^0x3FC0; NetBSD sys/arch/hpcmips/conf/VR41XX CASIO_CASSIOPEIAE_E55 buttons give ports 6-13
       "active 0". */
    void OnHostKey(uint8_t vk, bool key_up) override {
        uint32_t pin = 0;
        if (!emu_.Get<KeyboardMap>().BaseDeviceCode(vk, pin)) return;
        emu_.Get<Vr41xxGiu>().SetPinLevel(static_cast<int>(pin), key_up);
        emu_.Get<CasioCompanionAsicBoard>().LaunchButtonsChanged();
    }

private:
    void ReleaseAll() {
        auto& giu = emu_.Get<Vr41xxGiu>();
        for (int pin : kKeypadPins) giu.SetPinLevel(pin, true);
        emu_.Get<CasioCompanionAsicBoard>().LaunchButtonsChanged();
    }
};

}

REGISTER_SERVICE(CasioTomcatKeyboard);

}
