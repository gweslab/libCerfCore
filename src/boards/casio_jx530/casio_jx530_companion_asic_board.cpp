#include "../../peripherals/casio_companion_asic/casio_companion_asic_board.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include "../casio_key_word.h"
#include "casio_jx530_battery.h"
#include "casio_jx530_family_id.h"

namespace cerfcore {

namespace {

constexpr uint16_t kLaunchButtons     = 0x000Fu;
constexpr int      kLaunchButtonShift = 9;
constexpr uint16_t kVdetNoEvent       = 0x0003u;
constexpr uint16_t kVdetTripped = 0x0000u;

class CasioJx530CompanionAsicBoard : public CasioCompanionAsicBoard {
public:
    using CasioCompanionAsicBoard::CasioCompanionAsicBoard;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJx530;
    }

    void OnReady() override {
        emu_.Get<CasioKeyWord>().RegisterPressListener([this](uint16_t) { LaunchButtonsChanged(); });
    }

    uint16_t StrapPins() const override { return 0x0002u; }
    uint16_t VdetLines() const override {
        return emu_.Get<CasioJx530Battery>().Powered() ? kVdetNoEvent : kVdetTripped;
    }

    std::optional<uint16_t> Status16() const override { return std::nullopt; }
    std::optional<uint16_t> Status18() const override { return emu_.Get<CasioKeyWord>().Held(); }

    int                CardIreqGiuPin() const override { return 0; }
    int                CardStatusChangeGiuPin() const override { return 1; }
    std::optional<int> CardDetectGiuPin() const override { return 14; }

    uint16_t LaunchButtonsHeld() const override {
        return static_cast<uint16_t>((emu_.Get<CasioKeyWord>().Held() >> kLaunchButtonShift) & kLaunchButtons);
    }

    void DriveLaunchWake(bool asserted) override { emu_.Get<CasioKeyWord>().SetLaunchWake(asserted); }
};

}

REGISTER_SERVICE_AS(CasioJx530CompanionAsicBoard, CasioCompanionAsicBoard);

}
