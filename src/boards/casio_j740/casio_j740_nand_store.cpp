#include "casio_j740_nand_store.h"

#include "../../peripherals/samsung_k9f2808u0b/samsung_k9f2808u0b_geometry.h"
#include "casio_j740_family_id.h"
#include "casio_j740_nand_seed.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/cerf_paths.h>
#include <cerfcore/core/device_config.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/core/host_file_bytes.h>

#include <string>

namespace cerfcore {

REGISTER_SERVICE(CasioJ740NandStore);

CasioJ740NandStore::CasioJ740NandStore(CerfEmulator& emu)
    : Service(emu),
      image_(kPartName, kSamsungK9f2808u0bGeometry.blocks,
             [this](const char* message) { emu_.Get<Fatal>().UserError("%s", message); }) {}

bool CasioJ740NandStore::ShouldRegister() {
    return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJ740;
}

void CasioJ740NandStore::OnReady() {
    const DeviceConfig& cfg  = emu_.Get<DeviceConfig>();
    const std::string   path = ResolveDeviceFile(cfg.device_name, cfg.storage_nand);
    if (!HostFileNonEmpty(path) && !cfg.rom_be300_restore_image.empty())
        emu_.Get<CasioJ740NandSeed>().Seed(path);
    image_.Open(path);
}

}
