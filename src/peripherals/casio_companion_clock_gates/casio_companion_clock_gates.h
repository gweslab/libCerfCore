#pragma once

#include "../casio_companion_block/casio_companion_block.h"

#include <cstdint>

namespace cerfcore {

class StateWriter;
class StateReader;

class CasioCompanionClockGates : public CasioCompanionBlock<0x1100u, 0x100u> {
public:
    void   PowerOn() { gates_ = 0u; }
    Access Read(uint32_t companion_off, uint32_t& out) const;
    Access Write(uint32_t companion_off, uint32_t value);

    bool GateOn(uint32_t companion_off) const { return (gates_ & GateBit(companion_off)) != 0u; }

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

private:
    static uint32_t GateBit(uint32_t companion_off);

    uint32_t gates_ = 0u;
};

}
