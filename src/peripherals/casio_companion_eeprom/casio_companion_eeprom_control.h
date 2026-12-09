#pragma once

#include "../casio_companion_block/casio_companion_block.h"

#include <cstdint>

namespace cerfcore {

class StateWriter;
class StateReader;

class CasioCompanionEepromControl : public CasioCompanionBlock<0xA118u, 0x8u> {
public:
    void   PowerOn() { control_ = 0u; }
    Access Read(uint32_t companion_off, uint32_t& out) const;
    Access Write(uint32_t companion_off, uint32_t value);

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

private:
    uint32_t control_ = 0u;
};

}
