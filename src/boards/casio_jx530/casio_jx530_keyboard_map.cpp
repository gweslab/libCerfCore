#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/host/keyboard_map.h>
#include "casio_jx530_family_id.h"

#include <vector>

namespace cerfcore {

namespace {

constexpr char kLabelUp[]     = "Up";
constexpr char kLabelDown[]   = "Down";
constexpr char kLabelAction[] = "Action";
constexpr char kLabelExit[]     = "Exit";
constexpr char kLabelRecorder[] = "Voice Recorder";
constexpr char kLabelMenu[]     = "Menu";
constexpr char kLabelCalendar[] = "Calendar";
constexpr char kLabelContacts[] = "Contacts";
constexpr char kLabelPower[]    = "Power";

const std::vector<KeyBinding> kBindings = {
    { 0x21,  0, kLabelUp,     0, 0 },
    { 0x22,  1, kLabelDown,   0, 0 },
    { 0x0D,  2, kLabelAction, 0, 0 },
    { 0x1B,  3, kLabelExit,   0, 0 },
    { 0x26,  4, nullptr,      0, 0 },
    { 0x28,  5, nullptr,      0, 0 },
    { 0x27,  6, nullptr,      0, 0 },
    { 0x25,  7, nullptr,      0, 0 },
    { 0x70,  9, kLabelRecorder, 0, 0 },
    { 0x71, 12, kLabelMenu,     0, 0 },
    { 0x72, 11, kLabelCalendar, 0, 0 },
    { 0x73, 10, kLabelContacts, 0, 0 },
    { 0xDF, 15, kLabelPower,  0, 0 },
};

class CasioJx530KeyboardMap : public KeyboardMap {
public:
    using KeyboardMap::KeyboardMap;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJx530;
    }

    const std::vector<KeyBinding>& Bindings() const override { return kBindings; }
};

}

REGISTER_SERVICE_AS(CasioJx530KeyboardMap, KeyboardMap);

}
