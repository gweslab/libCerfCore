#include "../../socs/vr41xx/vr41xx_bcu_board.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include "../../core/board_config.h"
#include "../ram_param_id.h"
#include "casio_jx530_family_id.h"

#include <cstdint>

namespace cerfcore {

namespace {

constexpr uint32_t kBankBytes = 16u << 20;

class CasioJx530Vr4121BcuBoard : public Vr41xxBcuBoard {
public:
    using Vr41xxBcuBoard::Vr41xxBcuBoard;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJx530;
    }

    bool Sdram() const override { return false; }

    std::optional<Vr41xxDramWiring> DramWiring() const override {
        const uint32_t   bytes = emu_.Get<BoardConfig>().SelectedBytes(BoardConfigParamId::Ram);
        Vr41xxDramWiring wiring;
        for (uint32_t bank = 0; bank < bytes / kBankBytes; ++bank) wiring.bank_chip_bytes[bank] = kBankBytes;
        return wiring;
    }

    std::vector<Vr41xxBcuBootWrite> KernelEntryWrites() const override {
        return {
            { 0x00u, 0xE050u },
            { 0x04u, 0x3333u },
            { 0x0Au, 0x2754u },
        };
    }

    std::optional<Vr41xxRevision> Revision() const override { return std::nullopt; }
};

}

REGISTER_SERVICE_AS(CasioJx530Vr4121BcuBoard, Vr41xxBcuBoard);

}
