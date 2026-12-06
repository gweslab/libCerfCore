#include "asus_galaxy_family_id.h"
#include "../../socs/pxa27x/pxa27x_gpio.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/host/device_buttons.h>
#include <cerfcore/host/guest_deep_sleep.h>
#include <cerfcore/state/hibernation.h>

namespace cerfcore {
namespace {

constexpr uint32_t kPowerGpio = 0u;
constexpr char kPowerButtonId[] = "power";
constexpr char kPowerButtonName[] = "Power";

class AsusGalaxyDeviceButtons final : public DeviceButtons {
public:
    using DeviceButtons::DeviceButtons;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::AsusGalaxy;
    }

    void OnReady() override {
        DeviceButtons::OnReady();
        emu_.Get<Hibernation>().RegisterPostRestoreListener([this] { SetPowerPressed(false); });
        emu_.Get<GuestDeepSleep>().RegisterUserWakeInput([this] {
            SetPowerPressed(true);
            SetPowerPressed(false);
        });
    }

private:
    std::vector<ButtonSpec> BoardButtons() override {
        return {{kPowerButtonId, kPowerButtonName, [this] { SetPowerPressed(true); },
                 [this] { SetPowerPressed(false); }}};
    }

    void SetPowerPressed(bool pressed) {
        emu_.Get<Pxa27xGpio>().SetInputLevel(kPowerGpio, pressed);
    }
};

}

REGISTER_SERVICE_AS(AsusGalaxyDeviceButtons, DeviceButtons);

}
