#pragma once

#include "../casio_companion_block/casio_companion_block.h"

#include <cstdint>

namespace cerfcore {

class StateWriter;
class StateReader;

enum class CasioCompanionSiuControlAccess : uint8_t { kNotMine, kHandled, kRejected, kReset };

class CasioCompanionSiuControl : public CasioCompanionBlock<0x8600u, 0x4u, CasioCompanionSiuControlAccess> {
public:
    void   PowerOn() { value_ = 0u; }
    Access Read(uint32_t companion_off, uint32_t& out) const;
    Access Write(uint32_t companion_off, uint8_t value);

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

private:
    uint8_t value_ = 0u;
};

}
