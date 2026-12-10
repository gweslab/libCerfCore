#include "../../peripherals/nec_upd89041/nec_upd89041_strap_board.h"

#include "../../core/board_config.h"
#include "../ram_param_id.h"
#include "casio_j740_family_id.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>

#include <cstdint>

namespace cerfcore {

namespace {

constexpr uint32_t kBoardId      = 0x7100u;
constexpr uint32_t kStrapRam16Mb = 0x01u;
constexpr uint32_t kStrapPin6    = 0x40u;
constexpr uint32_t kRam16MbBytes = 16u * 1024u * 1024u;

class CasioJ740CompanionStraps : public NecUpd89041StrapBoard {
public:
    using NecUpd89041StrapBoard::NecUpd89041StrapBoard;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJ740;
    }

    void OnReady() override {
        const bool ram_16mb = emu_.Get<BoardConfig>().SelectedBytes(BoardConfigParamId::Ram) == kRam16MbBytes;
        straps_             = kStrapPin6 | (ram_16mb ? kStrapRam16Mb : 0u);
    }

    uint32_t BoardId() const override { return kBoardId; }
    uint32_t Straps() const override { return straps_; }

private:
    uint32_t straps_ = 0u;
};

}

REGISTER_SERVICE_AS(CasioJ740CompanionStraps, NecUpd89041StrapBoard);

}
