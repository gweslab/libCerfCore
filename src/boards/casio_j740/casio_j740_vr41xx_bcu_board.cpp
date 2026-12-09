#include "../../socs/vr41xx/vr41xx_bcu_board.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include "../../core/board_config.h"
#include "../ram_param_id.h"
#include "casio_j740_family_id.h"

namespace cerfcore {

namespace {

class CasioJ740Vr41xxBcuBoard : public Vr41xxBcuBoard {
public:
    using Vr41xxBcuBoard::Vr41xxBcuBoard;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJ740;
    }

    bool Sdram() const override { return true; }

    std::optional<Vr41xxDramWiring> DramWiring() const override {
        Vr41xxDramWiring wiring;
        wiring.bank_chip_bytes[0] = emu_.Get<BoardConfig>().SelectedBytes(BoardConfigParamId::Ram);
        return wiring;
    }

    std::vector<Vr41xxBcuBootWrite> KernelEntryWrites() const override { return {}; }

    std::optional<Vr41xxRevision> Revision() const override { return Vr41xxRevision{0u, 2u}; }
};

}

REGISTER_SERVICE_AS(CasioJ740Vr41xxBcuBoard, Vr41xxBcuBoard);

}
