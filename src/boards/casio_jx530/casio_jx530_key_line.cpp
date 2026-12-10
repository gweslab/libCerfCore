#include <cerfcore/core/service.h>

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include "../../socs/vr41xx/vr41xx_giu.h"
#include "../casio_key_word.h"
#include "casio_jx530_family_id.h"

#include <cstdint>

namespace cerfcore {

namespace {

constexpr int      kKeyLineGiuPin = 9;
constexpr uint16_t kScannedKeys   = 0x9EFFu;

class CasioJx530KeyLine : public Service {
public:
    using Service::Service;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJx530;
    }

    void OnReady() override {
        emu_.Get<CasioKeyWord>().RegisterPressListener([this](uint16_t) { Drive(); });
        Drive();
    }

private:
    void Drive() {
        const bool held = (emu_.Get<CasioKeyWord>().Held() & kScannedKeys) != 0u;
        emu_.Get<Vr41xxGiu>().SetPinLevel(kKeyLineGiuPin, held);
    }
};

}

REGISTER_SERVICE(CasioJx530KeyLine);

}
