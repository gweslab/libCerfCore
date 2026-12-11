#include "pxa27x_ffuart.h"

#include "../uart_line_device.h"

namespace cerfcore {

void Pxa27xFfuart::SaveState(StateWriter& w) {
    Pxa27xUart16550::SaveState(w);
    if (board_peripheral_state_) board_peripheral_state_->SaveState(w);
}

void Pxa27xFfuart::RestoreState(StateReader& r) {
    Pxa27xUart16550::RestoreState(r);
    if (board_peripheral_state_) board_peripheral_state_->RestoreState(r);
}

REGISTER_SERVICE(Pxa27xFfuart);

}
