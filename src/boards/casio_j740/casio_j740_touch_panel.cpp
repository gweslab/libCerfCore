#include "../../peripherals/nec_upd89041/nec_upd89041_touch_board.h"
#include "casio_j740_family_id.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>

namespace cerfcore {

namespace {

constexpr int kTargetTopY       = 64;
constexpr int kTargetLeftX      = 24;
constexpr int kTargetSpan       = 192;
constexpr int kRawXAtTopTwice   = 2090;
constexpr int kRawXSpanTwice    = 3373;
constexpr int kRawYAtLeftThrice = 9224;
constexpr int kRawYSpanThrice   = 6230;

class CasioJ740TouchPanel : public NecUpd89041TouchBoard {
public:
    using NecUpd89041TouchBoard::NecUpd89041TouchBoard;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJ740;
    }

    CasioCompanionTouch::PanelPoint PanelToAdc(int panel_x, int panel_y) const override {
        const int raw_x =
            (kRawXAtTopTwice * kTargetSpan + (panel_y - kTargetTopY) * kRawXSpanTwice) / (2 * kTargetSpan);
        const int raw_y =
            (kRawYAtLeftThrice * kTargetSpan - (panel_x - kTargetLeftX) * kRawYSpanThrice) / (3 * kTargetSpan);
        return {raw_x, raw_y};
    }
};

}

REGISTER_SERVICE_AS(CasioJ740TouchPanel, NecUpd89041TouchBoard);

}
