#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/host/keyboard_input.h>
#include <cerfcore/host/keyboard_map.h>
#include <cerfcore/host/keyboard_router.h>
#include "casio_j740/casio_j740_family_id.h"
#include "casio_jx530/casio_jx530_family_id.h"
#include "casio_jx670/casio_jx670_family_id.h"
#include "casio_key_word.h"

#include <cstdint>
#include <string>

namespace cerfcore {

namespace {

class CasioKeyWordKeyboard : public KeyboardInput {
public:
    using KeyboardInput::KeyboardInput;

    bool ShouldRegister() override {
        const auto f = emu_.Get<BoardContext>().GetBoardFamilyId();
        return f == BoardFamilyId::CasioJx670 || f == BoardFamilyId::CasioJx530 || f == BoardFamilyId::CasioJ740;
    }

    void OnReady() override { emu_.Get<KeyboardRouter>().Register(this); }

    static constexpr char kSourceName[] = "Cassiopeia buttons";
    std::string SourceName() const override { return kSourceName; }

    void OnHostKey(uint8_t vk, bool key_up) override {
        uint32_t bit = 0;
        if (!emu_.Get<KeyboardMap>().BaseDeviceCode(vk, bit)) return;
        emu_.Get<CasioKeyWord>().SetHeld(static_cast<uint16_t>(1u << bit), !key_up);
    }
};

}

REGISTER_SERVICE(CasioKeyWordKeyboard);

}
