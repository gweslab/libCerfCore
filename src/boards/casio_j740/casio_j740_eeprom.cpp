#include "casio_j740_eeprom.h"

#include "../../core/board_parts.h"
#include "casio_j740_eeprom_part_id.h"
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/cerf_paths.h>
#include <cerfcore/core/device_config.h>

namespace cerfcore {

namespace {

constexpr uint8_t  kDeviceAddress  = 0x50u;
constexpr uint16_t kPageNotKnown   = 0u;
constexpr uint8_t  kErasedCell     = 0xFFu;

}

REGISTER_SERVICE(CasioJ740Eeprom);

bool CasioJ740Eeprom::ShouldRegister() { return emu_.Get<BoardParts>().Has(PartId::CasioJ740Eeprom); }

void CasioJ740Eeprom::FillCells() { Cells().fill(kErasedCell); }

uint8_t CasioJ740Eeprom::DeviceAddress() const { return kDeviceAddress; }

uint16_t CasioJ740Eeprom::PageBytes() const { return kPageNotKnown; }

const char* CasioJ740Eeprom::PartName() const { return "BE-300 EEPROM"; }

std::string CasioJ740Eeprom::StoragePath() const {
    const DeviceConfig& cfg = emu_.Get<DeviceConfig>();
    return ResolveDeviceFile(cfg.device_name, cfg.storage_eeprom);
}

}
