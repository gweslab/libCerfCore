#include "asus_galaxy_family_id.h"
#include "asus_galaxy_io_expander.h"
#include "../../socs/pxa27x/pxa27x_gpio.h"
#include "../../socs/pxa27x/pxa27x_keypad.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/host/keyboard_input.h>
#include <cerfcore/host/keyboard_map.h>
#include <cerfcore/host/keyboard_router.h>

#include <array>
#include <cstdint>
#include <vector>

namespace cerfcore {
namespace {

constexpr uint32_t MatrixCell(uint32_t row, uint32_t column) { return row * 8u + column; }

constexpr uint32_t kJoystick = 0x100;
constexpr uint32_t kExpander = 0x200;
constexpr uint8_t kUp = 1u << 0;
constexpr uint8_t kDown = 1u << 1;
constexpr uint8_t kLeft = 1u << 2;
constexpr uint8_t kRight = 1u << 3;
constexpr uint8_t kCenter = 1u << 4;

using FrontKey = AsusGalaxyIoExpander::FrontKey;
constexpr uint32_t ExpanderKey(FrontKey key) { return kExpander | static_cast<uint32_t>(key); }

/* ASUS pxa27x_keypad_Us.dll: the matrix table is at 0x0125C62C.
   The scanner at 0x01254DF8 turns codes 0x13 and 0x1F into the OK and
   mode-switch chords. The handler at 0x0125527C reads Call, End, Clear
   and Start from active-low inputs on the I2C expander. */
const std::vector<KeyBinding> kBindings = {
    {0x30, MatrixCell(1, 5), nullptr,          0, 0},
    {0x31, MatrixCell(2, 0), nullptr,          0, 0},
    {0x32, MatrixCell(1, 0), nullptr,          0, 0},
    {0x33, MatrixCell(0, 0), nullptr,          0, 0},
    {0x34, MatrixCell(2, 1), nullptr,          0, 0},
    {0x35, MatrixCell(1, 1), nullptr,          0, 0},
    {0x36, MatrixCell(0, 1), nullptr,          0, 0},
    {0x37, MatrixCell(2, 2), nullptr,          0, 0},
    {0x38, MatrixCell(1, 2), nullptr,          0, 0},
    {0x39, MatrixCell(0, 2), nullptr,          0, 0},
    {0x70, MatrixCell(0, 4), "Left soft key",  0, 0},
    {0x71, MatrixCell(0, 3), "Right soft key", 0, 0},
    {0x72, ExpanderKey(FrontKey::Call), "Call", 0, 0},
    {0x73, ExpanderKey(FrontKey::End),  "End",  0, 0},
    {0x5B, ExpanderKey(FrontKey::Start), "Start", 0, 0},
    {0x08, ExpanderKey(FrontKey::Clear), "Clear", 0, 0},
    {0x75, MatrixCell(1, 3), "OK / Close",    0, 0},
    {0x76, MatrixCell(1, 4), "Mode / Task switcher", 0, 0},
    {0x77, MatrixCell(2, 5), "*",              0, 0},
    {0x78, MatrixCell(0, 5), "#",              0, 0},
    {0x26, kJoystick | kUp,     nullptr,      0, 0},
    {0x28, kJoystick | kDown,   nullptr,      0, 0},
    {0x25, kJoystick | kLeft,   nullptr,      0, 0},
    {0x27, kJoystick | kRight,  nullptr,      0, 0},
    {0x0D, kJoystick | kCenter, nullptr,      0, 0},
};

/* The ROM reads these active-low GPxLR inputs at 0x012542AC. Its
   contact table at 0x0125C208 maps overlapping contacts to directions. */
constexpr std::array<uint32_t, 5> kJoystickGpios = {87, 23, 90, 26, 95};
constexpr uint8_t kDirectionContacts[] = {
    0x00, 0x15, 0x1A, 0x00, 0x1C, 0x14, 0x18, 0x00,
    0x13, 0x11, 0x12, 0x00, 0x00, 0x00, 0x00, 0x00,
};

class AsusGalaxyKeyboardMap : public KeyboardMap {
public:
    using KeyboardMap::KeyboardMap;

    bool ShouldRegister() override {
        auto* bd = emu_.TryGet<BoardContext>();
        return bd && bd->GetBoardFamilyId() == BoardFamilyId::AsusGalaxy;
    }

    const std::vector<KeyBinding>& Bindings() const override { return kBindings; }
};

class AsusGalaxyKeyboardInput : public KeyboardInput {
public:
    using KeyboardInput::KeyboardInput;

    bool ShouldRegister() override {
        auto* bd = emu_.TryGet<BoardContext>();
        return bd && bd->GetBoardFamilyId() == BoardFamilyId::AsusGalaxy;
    }

    void OnReady() override {
        UpdateJoystick();
        emu_.Get<KeyboardRouter>().Register(this);
    }

    void OnHostKey(uint8_t vk, bool key_up) override {
        uint32_t code;
        if (!emu_.Get<KeyboardMap>().BaseDeviceCode(vk, code)) return;
        if (code & kExpander) {
            auto& expander = static_cast<AsusGalaxyIoExpander&>(emu_.Get<Pxa27xI2cDevice>());
            expander.SetFrontKeyPressed(static_cast<FrontKey>(code & 0xFFu), !key_up);
            return;
        }
        if (code < kJoystick) {
            emu_.Get<Pxa27xKeypad>().SetMatrixKey(code / 8u, code % 8u, !key_up);
            return;
        }
        const uint8_t button = static_cast<uint8_t>(code);
        if (key_up) joystick_ &= static_cast<uint8_t>(~button);
        else        joystick_ |= button;
        UpdateJoystick();
    }

private:
    void UpdateJoystick() {
        const uint8_t directions = joystick_ & 0x0Fu;
        const uint8_t contacts = directions ? kDirectionContacts[directions] : joystick_ & kCenter;
        auto& gpio = emu_.Get<Pxa27xGpio>();
        for (std::size_t i = 0; i < kJoystickGpios.size(); ++i)
            gpio.SetInputLevel(kJoystickGpios[i], (contacts & (1u << i)) == 0u);
    }

    uint8_t joystick_ = 0;
};

}  // namespace

REGISTER_SERVICE_AS(AsusGalaxyKeyboardMap, KeyboardMap);
REGISTER_SERVICE(AsusGalaxyKeyboardInput);

}
