#pragma once

#include "../casio_companion_block/casio_companion_block.h"

#include <cstdint>

namespace cerfcore {

class StateWriter;
class StateReader;

class CasioCompanionSerialLatches : public CasioCompanionBlock<0xA1C0u, 0x8u> {
public:
    void   PowerOn();
    Access ReadHalf(uint32_t companion_off, uint32_t& out) const { return Read(companion_off, out); }
    Access WriteHalf(uint32_t companion_off, uint16_t value) { return Write(companion_off, value); }
    Access ReadWord(uint32_t companion_off, uint32_t& out) const { return Read(companion_off, out); }
    Access WriteWord(uint32_t companion_off, uint32_t value) { return Write(companion_off, value); }

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

private:
    Access Read(uint32_t companion_off, uint32_t& out) const;
    Access Write(uint32_t companion_off, uint32_t value);

    uint16_t a1c0_ = 0u;
    uint16_t a1c4_ = 0u;
};

}
