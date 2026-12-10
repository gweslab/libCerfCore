#include "boot_mode.h"

#include <cerfcore/boot/rom_parser_service.h>

#include <cerfcore/boards/board_context.h>
#include "flat_container_placing_mode_id.h"
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/device_config.h>
#include <cerfcore/core/fatal.h>

namespace cerfcore {

namespace {

class XipPlaceBoot : public BootMode {
public:
    using BootMode::BootMode;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetRomPlacingMode()
            == RomPlacingModeId::FlatContainer;
    }

    void OnReady() override {
        BootMode::OnReady();
        if (!emu_.Get<RomParserService>().Ok()) {
            emu_.Get<Fatal>().UserError("device '%s': the ROM holds no image CERF can boot",
                                        emu_.Get<DeviceConfig>().device_name.c_str());
        }
    }

    ColdEntry Entry() override {
        return {ColdEntry::Kind::kKernelVirtual, emu_.Get<RomParserService>().EntryVa()};
    }
};

}  /* namespace */

REGISTER_SERVICE_AS(XipPlaceBoot, BootMode);

}
