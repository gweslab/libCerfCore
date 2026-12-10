#pragma once

#include <cstdint>

namespace cerfcore {

class Eeprom93cxx;
class StateWriter;
class StateReader;

class CasioJx670EepromPort {
public:
    void Init(Eeprom93cxx& chip) { chip_ = &chip; }

    bool TryReadWord (uint32_t off, uint32_t& out);
    bool TryWriteWord(uint32_t off, uint32_t  value);

    void PowerOnRegisters();

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

private:
    Eeprom93cxx* chip_      = nullptr;
    uint32_t     ctrl_a110_ = 0u;
    uint16_t     capture_   = 0u;
};

}
