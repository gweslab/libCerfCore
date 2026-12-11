#include "asus_galaxy_family_id.h"
#include "../../peripherals/wolfson_wm9713/wm9713_master_clocks.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>

namespace cerfcore {

namespace {

class AsusGalaxyCodecClocks : public Wm9713MasterClocks {
public:
    using Wm9713MasterClocks::Wm9713MasterClocks;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::AsusGalaxy;
    }

    /* drvlib.dll at 0x03DE3FD8 requires vendor ID 0x4C13, then writes
       R44 = 0x0B80. WM9713L rev. 4.0, Table 3 selects external MCLKA
       without doubling. Figure 10 specifies nominal AC'97 CLK at 24.576 MHz. */
    uint64_t MclkaHz() const override { return 24576000u; }
    uint64_t MclkbHz() const override { return 0u; }
};

}  // namespace

REGISTER_SERVICE_AS(AsusGalaxyCodecClocks, Wm9713MasterClocks);

}
