#include "casio_j740_family_id.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/host/keyboard_map.h>

#include <vector>

namespace cerfcore {

namespace {

constexpr char kLabelOk[]       = "OK";
constexpr char kLabelLauncher[] = "Launcher";
constexpr char kLabelPower[]    = "Power";

const std::vector<KeyBinding> kBindings = {
    { 0x0D,  2, kLabelOk,       0, 0 },
    { 0x1B,  3, nullptr,        0, 0 },
    { 0x26,  4, nullptr,        0, 0 },
    { 0x28,  5, nullptr,        0, 0 },
    { 0x27,  6, nullptr,        0, 0 },
    { 0x25,  7, nullptr,        0, 0 },
    { 0x7B, 12, kLabelLauncher, 0, 0 },
    { 0xDF, 15, kLabelPower,    0, 0 },
};

class CasioJ740KeyboardMap : public KeyboardMap {
public:
    using KeyboardMap::KeyboardMap;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJ740;
    }

    const std::vector<KeyBinding>& Bindings() const override { return kBindings; }
};

}

REGISTER_SERVICE_AS(CasioJ740KeyboardMap, KeyboardMap);

}
