#pragma once

#include "../../peripherals/eeprom_93cxx/eeprom_93cxx.h"

#include <cstdint>
#include <string>

namespace cerfcore {

class CasioJx670Eeprom : public Eeprom93cxx {
public:
    using Eeprom93cxx::Eeprom93cxx;

    bool ShouldRegister() override;

protected:
    uint8_t     AddressBits() const override;
    uint16_t    WordCount() const override;
    const char* PartName() const override;
    std::string StoragePath() const override;
};

}
