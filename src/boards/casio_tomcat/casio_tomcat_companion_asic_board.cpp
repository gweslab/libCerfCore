#include "../../peripherals/casio_companion_asic/casio_companion_asic_board.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include "../../socs/vr41xx/vr41xx_giu.h"
#include "../../socs/vr41xx/vr41xx_pmu.h"
#include "casio_tomcat_family_id.h"

namespace cerfcore {

namespace {

constexpr int kFirstLaunchButtonPin = 8;
constexpr int kLaunchButtonCount    = 4;

class CasioTomcatCompanionAsicBoard : public CasioCompanionAsicBoard {
public:
    using CasioCompanionAsicBoard::CasioCompanionAsicBoard;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioTomcat;
    }

    uint16_t StrapPins() const override { return 0x0002u; }
    uint16_t VdetLines() const override { return 0x0003u; }

    std::optional<uint16_t> Status16() const override { return 0x0000u; }
    std::optional<uint16_t> Status18() const override { return std::nullopt; }

    int                CardIreqGiuPin() const override { return 0; }
    int                CardStatusChangeGiuPin() const override { return 1; }
    std::optional<int> CardDetectGiuPin() const override { return std::nullopt; }

    uint16_t LaunchButtonsHeld() const override {
        auto&    giu  = emu_.Get<Vr41xxGiu>();
        uint16_t held = 0u;
        for (int n = 0; n < kLaunchButtonCount; ++n) {
            if (!giu.GetPinLevel(kFirstLaunchButtonPin + n)) held = static_cast<uint16_t>(held | (1u << n));
        }
        return held;
    }

    void DriveLaunchWake(bool asserted) override { emu_.Get<Vr41xxPmu>().SetPowerSwitch(asserted); }
};

}

REGISTER_SERVICE_AS(CasioTomcatCompanionAsicBoard, CasioCompanionAsicBoard);

}
