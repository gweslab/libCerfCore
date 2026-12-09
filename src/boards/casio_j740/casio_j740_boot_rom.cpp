#include <cerfcore/core/service.h>

#include "casio_j740_boot_rom_area.h"
#include "casio_j740_family_id.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/cerf_paths.h>
#include <cerfcore/core/device_config.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/core/host_file_bytes.h>
#include <cerfcore/core/log.h>
#include <cerfcore/cpu/emulated_memory.h>

#include <cstdint>
#include <string>
#include <vector>

namespace cerfcore {

namespace {

class CasioJ740BootRom : public Service {
public:
    using Service::Service;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJ740;
    }

    void OnReady() override {
        const DeviceConfig&  cfg  = emu_.Get<DeviceConfig>();
        const std::string    path = ResolveDeviceFile(cfg.device_name, cfg.rom_primary);
        std::vector<uint8_t> bytes;
        if (!TryReadHostFileBytes(path, bytes))
            emu_.Get<Fatal>().UserError("boot ROM: cannot read '%s'", path.c_str());
        if (bytes.size() != kCasioJ740BootRomBytes)
            emu_.Get<Fatal>().UserError("boot ROM: '%s' holds %zu bytes; the mask ROM holds %u bytes",
                                        path.c_str(), bytes.size(), kCasioJ740BootRomBytes);
        emu_.Get<EmulatedMemory>().LoadContents(kCasioJ740BootRomPa, bytes.data(), bytes.size());
        LOG(Boot, "boot ROM: '%s' at PA 0x%08X\n", path.c_str(), kCasioJ740BootRomPa);
    }
};

}

REGISTER_SERVICE(CasioJ740BootRom);

}
