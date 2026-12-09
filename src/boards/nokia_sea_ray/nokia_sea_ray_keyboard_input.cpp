#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/host/keyboard_input.h>
#include <cerfcore/host/keyboard_map.h>
#include <cerfcore/host/keyboard_router.h>
#include <cerfcore/host/machine_indicators.h>
#include <cerfcore/host/machine_object_tree.h>
#include <cerfcore/state/hibernation.h>
#include "../../peripherals/qualcomm_pm8058/pm8058_keypad.h"
#include "../../peripherals/qualcomm_pm8058/pm8058_power_key.h"
#include <cerfcore/boards/board_context.h>
#include "nokia_sea_ray_family_id.h"
#include "nokia_sea_ray_power_key_code.h"
#include "nokia_sea_ray_touch_keys.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace cerfcore {

namespace {

constexpr uint32_t kRowShift = 8u;
constexpr uint32_t kColMask  = 0xFFu;

class NokiaSeaRayKeyboardInput : public KeyboardInput {
public:
    using KeyboardInput::KeyboardInput;

    bool ShouldRegister() override {
        auto* bd = emu_.TryGet<BoardContext>();
        return bd && bd->GetBoardFamilyId() == BoardFamilyId::NokiaSeaRay;
    }

    void OnReady() override {
        emu_.Get<KeyboardRouter>().Register(this);
        emu_.Get<Hibernation>().RegisterPostRestoreListener([this] { touch_keys_down_.fill(false); });
    }

    void OnHostKey(uint8_t vk, bool key_up) override {
        uint32_t code = 0;
        if (!emu_.Get<KeyboardMap>().BaseDeviceCode(vk, code)) return;
        if (code == kNokiaSeaRayPowerKeyCode) {
            emu_.Get<Pm8058PowerKey>().SetPressed(!key_up);
            return;
        }
        if (code >= kNokiaSeaRayTouchKeyCodeBase && code < NokiaSeaRayTouchKeyCode(kNokiaSeaRayTouchKeys.size())) {
            SetTouchKey(code - kNokiaSeaRayTouchKeyCodeBase, !key_up);
            return;
        }
        emu_.Get<Pm8058Keypad>().SetKeyPressed(code >> kRowShift,
                                               code & kColMask, !key_up);
    }

private:
    void SetTouchKey(size_t index, bool down) {
        if (touch_keys_down_[index] == down) return;
        touch_keys_down_[index] = down;
        auto* button = emu_.Get<MachineObjectTree>().FindAs<MachineButton>({kNokiaSeaRayTouchKeys[index].id});
        if (down) {
            button->Down();
        } else {
            button->Up();
        }
    }

    std::array<bool, kNokiaSeaRayTouchKeys.size()> touch_keys_down_{};
};

}

REGISTER_SERVICE(NokiaSeaRayKeyboardInput);

}
