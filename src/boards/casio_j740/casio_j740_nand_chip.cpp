#include "../../peripherals/nec_upd89041/nec_upd89041_nand_chip.h"

#include "../../peripherals/nand/small_page_nand_flash.h"
#include "../../peripherals/samsung_k9f2808u0b/samsung_k9f2808u0b_geometry.h"
#include "casio_j740_family_id.h"
#include "casio_j740_nand_store.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/socs/guest_cpu_reset.h>

#include <optional>

namespace cerfcore {

namespace {

class CasioJ740NandChip : public NecUpd89041NandChip {
public:
    using NecUpd89041NandChip::NecUpd89041NandChip;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJ740;
    }

    void OnReady() override {
        chip_.emplace(emu_, CasioJ740NandStore::kPartName, kSamsungK9f2808u0bGeometry,
                      emu_.Get<CasioJ740NandStore>().Store());
        PowerUp();
        emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind kind) {
            if (kind == ResetLineKind::Rtc) PowerUp();
        });
    }

    SmallPageNandFlash& Chip() override { return *chip_; }

private:
    void PowerUp() {
        chip_->PowerUp();
        chip_->SetWriteProtect(false);
    }

    std::optional<SmallPageNandFlash> chip_;
};

}

REGISTER_SERVICE_AS(CasioJ740NandChip, NecUpd89041NandChip);

}
