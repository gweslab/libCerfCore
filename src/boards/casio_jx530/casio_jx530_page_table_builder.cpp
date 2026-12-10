#include "../unmapped_window_dram_rom_page_table_builder.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include "../../socs/vr4121/vr4121_dram_area.h"
#include "casio_jx530_family_id.h"

namespace cerfcore {

namespace {

class CasioJx530PageTableBuilder : public UnmappedWindowDramRomPageTableBuilder {
public:
    using UnmappedWindowDramRomPageTableBuilder::UnmappedWindowDramRomPageTableBuilder;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJx530;
    }

    void OnReady() override {
        SetRamParamDram(kVr4121DramPaBase, kVr4121DramBytes, DramRepeat::kNever);
        UnmappedWindowDramRomPageTableBuilder::OnReady();
    }
};

}

REGISTER_SERVICE_AS(CasioJx530PageTableBuilder, PageTableBuilder);

}
