#include "../../peripherals/nec_upd89041/nec_upd89041_lcd_board.h"

#include "casio_j740_family_id.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/state_stream.h>

#include <cstdint>

namespace cerfcore {

namespace {

constexpr uint16_t kLineLatch = 0x1u;
constexpr uint16_t kLineClock = 0x2u;
constexpr uint16_t kLineData  = 0x4u;
constexpr uint32_t kWordMask  = 0xFFu;

class CasioJ740PanelContrast : public NecUpd89041LcdBoard {
public:
    using NecUpd89041LcdBoard::NecUpd89041LcdBoard;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJ740;
    }

    void OnReady() override {
        emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind kind) {
            if (kind == ResetLineKind::Rtc) PowerOn();
        });
    }

    void DrivePanelSerial(uint16_t previous, uint16_t lines) override {
        const uint16_t rising = static_cast<uint16_t>(lines & ~previous);
        if (rising & kLineClock) shift_ = ((shift_ << 1) | ((lines & kLineData) ? 1u : 0u)) & kWordMask;
        if (rising & kLineLatch) contrast_ = shift_;
    }

    void SaveState(StateWriter& w) override {
        w.Write("panel_contrast_shift", shift_);
        w.Write("panel_contrast", contrast_);
    }

    void RestoreState(StateReader& r) override {
        r.Read("panel_contrast_shift", shift_);
        r.Read("panel_contrast", contrast_);
    }

private:
    void PowerOn() {
        shift_    = 0;
        contrast_ = 0;
    }

    uint32_t shift_    = 0;
    uint32_t contrast_ = 0;
};

}

REGISTER_SERVICE_AS(CasioJ740PanelContrast, NecUpd89041LcdBoard);

}
