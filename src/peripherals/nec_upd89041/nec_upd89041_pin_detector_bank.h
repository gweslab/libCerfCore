#pragma once

#include "../casio_companion_block/casio_companion_block.h"
#include "../casio_companion_pins/casio_companion_pin_word.h"
#include "../casio_companion_siu/casio_companion_serial_dock_pin.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace cerfcore {

class StateWriter;
class StateReader;

class NecUpd89041PinDetectorBank : public CasioCompanionBlock<0x1040u, 0x24u> {
public:
    static constexpr size_t kPinCount = 5u;

    void   PowerOn();
    Access ReadWord(uint32_t companion_off, uint32_t& out) const;
    Access ReadHalf(uint32_t companion_off, uint32_t& out) const;
    Access WriteWord(uint32_t companion_off, uint32_t value);
    Access WriteHalf(uint32_t companion_off, uint16_t value) const;
    bool   IrqPending() const { return Summary() != 0u; }

    void SetPinLevel(uint32_t pin, bool high);
    bool DockLevel() const { return dock_.Level(); }

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

private:
    static size_t Slot(uint32_t companion_off);
    static size_t SlotOfPin(uint32_t pin);
    static std::array<CasioCompanionPinWord, kPinCount> MakePins();

    uint32_t Summary() const;

    std::array<CasioCompanionPinWord, kPinCount> pins_ = MakePins();
    CasioCompanionSerialDockPin                  dock_;
};

}
