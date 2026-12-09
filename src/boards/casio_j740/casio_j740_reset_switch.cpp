#include "../../peripherals/nec_upd89041/nec_upd89041_kj_reset.h"
#include "../../socs/reset_switch.h"
#include "casio_j740_family_id.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>

namespace cerfcore {

namespace {

class CasioJ740ResetSwitch final : public ResetSwitch {
public:
    using ResetSwitch::ResetSwitch;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJ740;
    }

    void Press() override { emu_.Get<NecUpd89041KjReset>().Deliver(); }
};

}

REGISTER_SERVICE_AS(CasioJ740ResetSwitch, ResetSwitch);

}
