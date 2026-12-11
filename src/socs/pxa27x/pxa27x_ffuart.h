#pragma once

#include "pxa27x_uart16550.h"

namespace cerfcore {

class UartLineDevice;

// Intel PXA27x Developer's Manual 280000-001, Tables 28-7 and 25-2.
class Pxa27xFfuart : public Pxa27xUart16550 {
public:
    using Pxa27xUart16550::Pxa27xUart16550;

    uint32_t MmioBase() const override { return 0x40100000u; }

    // Append the wired peripheral's state to the existing UART state layout.
    void SetBoardPeripheralState(UartLineDevice* device) { board_peripheral_state_ = device; }
    void SaveState(StateWriter& writer) override;
    void RestoreState(StateReader& reader) override;

protected:
    uint32_t    IntcBit() const override { return 22u; }
    const char* Name()    const override { return "FFUART"; }

private:
    UartLineDevice* board_peripheral_state_ = nullptr;
};

}
