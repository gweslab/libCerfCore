#pragma once

#include "../casio_companion_block/casio_companion_block.h"
#include "../casio_companion_pins/casio_companion_pin_word.h"

#include <cstdint>

namespace cerfcore {

class StateWriter;
class StateReader;

class CasioCompanionSerialDockPin : public CasioCompanionBlock<0x1054u, 0x4u> {
public:
    void   PowerOn() { pin_.PowerOn(); }
    Access Read(uint32_t companion_off, uint32_t& out) const;
    Access Write(uint32_t companion_off, uint32_t value);
    bool   Interrupt() const { return pin_.Interrupt(); }
    void   SetLevel(bool high) { pin_.SetLevel(high); }
    bool   Level() const { return pin_.Level(); }

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

private:
    CasioCompanionPinWord pin_{true};
};

}
