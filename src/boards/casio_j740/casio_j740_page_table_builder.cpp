#include "../unmapped_window_dram_rom_page_table_builder.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include "../../socs/vr4131/vr4131_address_space.h"
#include "casio_j740_boot_rom_area.h"
#include "casio_j740_family_id.h"

namespace cerfcore {

namespace {

class CasioJ740PageTableBuilder : public UnmappedWindowDramRomPageTableBuilder {
public:
    explicit CasioJ740PageTableBuilder(CerfEmulator& emu)
        : UnmappedWindowDramRomPageTableBuilder(
              emu, {},
              { CachedWindowVa(kCasioJ740BootRomPa), kCasioJ740BootRomPa, kCasioJ740BootRomBytes }) {}

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJ740;
    }

    void OnReady() override {
        SetRamParamDram(kVr4131DramPaBase, kVr4131DramBytes, DramRepeat::kNever);
        UnmappedWindowDramRomPageTableBuilder::OnReady();
    }
};

}

REGISTER_SERVICE_AS(CasioJ740PageTableBuilder, PageTableBuilder);

}
