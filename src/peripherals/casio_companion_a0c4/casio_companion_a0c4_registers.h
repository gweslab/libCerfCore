#pragma once

#include "../casio_companion_block/casio_companion_block.h"

#include <cstdint>

namespace cerfcore {

class StateWriter;
class StateReader;

enum class CasioCompanionA0c4Access : uint8_t { kNotMine, kHandled, kRejected, kWarmReset };

class CasioCompanionA0c4Registers : public CasioCompanionBlock<0xA0C4u, 0x14u, CasioCompanionA0c4Access> {
public:
    void   PowerOn();
    Access Read(uint32_t companion_off, uint32_t& out) const;
    Access Write(uint32_t companion_off, uint32_t value);
    bool   BackupCellSelected() const;

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

private:
    uint32_t reset_control_ = 0u;
    uint32_t reg_a0cc_      = 0u;
    uint32_t reg_a0d4_      = 0u;
    bool     reset_armed_   = false;
};

}
