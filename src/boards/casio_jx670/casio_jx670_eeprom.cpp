#include "casio_jx670_eeprom.h"

#include "../../core/board_parts.h"
#include "casio_jx670_eeprom_part_id.h"
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/cerf_paths.h>
#include <cerfcore/core/device_config.h>

namespace cerfcore {

namespace {

constexpr uint8_t  kAddressBits = 8u;
constexpr uint16_t kWordCount   = 128u;

}

REGISTER_SERVICE(CasioJx670Eeprom);

bool CasioJx670Eeprom::ShouldRegister() { return emu_.Get<BoardParts>().Has(PartId::CasioJx670Eeprom); }

uint8_t CasioJx670Eeprom::AddressBits() const { return kAddressBits; }

uint16_t CasioJx670Eeprom::WordCount() const { return kWordCount; }

const char* CasioJx670Eeprom::PartName() const { return "JX670 EEPROM"; }

std::string CasioJx670Eeprom::StoragePath() const {
    const DeviceConfig& cfg = emu_.Get<DeviceConfig>();
    return ResolveDeviceFile(cfg.device_name, cfg.storage_eeprom);
}

}
