#include <cerfcore/core/service.h>

#include "../../boards/casio_j740/casio_j740_family_id.h"
#include "../../boards/casio_jx670/casio_jx670_family_id.h"
#include "../../socs/vr41xx/vr41xx_giu.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>

namespace cerfcore {

namespace {

constexpr int kPowerOkPins[] = {9, 11};
constexpr int kPowerFaultPin = 10;

class CasioPowerStatusPins : public Service {
public:
    using Service::Service;

    bool ShouldRegister() override {
        const auto family = emu_.Get<BoardContext>().GetBoardFamilyId();
        return family == BoardFamilyId::CasioJx670 || family == BoardFamilyId::CasioJ740;
    }

    void OnReady() override {
        auto& giu = emu_.Get<Vr41xxGiu>();
        for (int pin : kPowerOkPins) giu.SetPinLevel(pin, true);
        giu.SetPinLevel(kPowerFaultPin, false);
    }
};

}

REGISTER_SERVICE(CasioPowerStatusPins);

}
