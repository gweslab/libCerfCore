#include "nec_upd89041_siu.h"

#include "../../core/board_parts.h"
#include "nec_upd89041_comm_mode.h"
#include "nec_upd89041_part_id.h"
#include "nec_upd89041_pin_detectors.h"
#include "nec_upd89041_serial_dock_board.h"

#include <cerfcore/core/log.h>

namespace cerfcore {

REGISTER_SERVICE(NecUpd89041Siu);

bool NecUpd89041Siu::ShouldRegister() { return emu_.Get<BoardParts>().Has(PartId::NecUpd89041); }

void NecUpd89041Siu::OnReady() {
    comm_ = &emu_.Get<NecUpd89041CommMode>();
    pins_ = &emu_.Get<NecUpd89041PinDetectors>();
    Uart16550::OnReady();
    dock_board_                      = &emu_.Get<NecUpd89041SerialDockBoard>();
    const NecUpd89041SerialDock dock = dock_board_->ForSiu();
    carrier_pin_                     = dock.carrier_pin;
    Port().AttachCradle(emu_, dock.port, SerialCradleMount::kCableEnd);
    dock_board_->AttachSerialLine(Port());
    LOG(Periph, "[UART] CompanionSIU attached as serial endpoint line '%s'\n", dock.port.name.c_str());
}

void NecUpd89041Siu::SetModemInputs(bool cts, bool dsr, bool ri, bool dcd) {
    CasioCompanionSiu::SetModemInputs(cts, dsr, ri, false);
    pins_->SetPinLevel(carrier_pin_, !dcd);
}

void NecUpd89041Siu::SaveState(StateWriter& w) {
    dock_board_->SaveDock(w);
    CasioCompanionSiu::SaveState(w);
}

void NecUpd89041Siu::RestoreState(StateReader& r) {
    dock_board_->RestoreDock(r);
    CasioCompanionSiu::RestoreState(r);
}

void NecUpd89041Siu::OnLineReset(ResetLineKind kind) {
    if (kind == ResetLineKind::Rtc) CasioCompanionSiu::OnLineReset(kind);
}

void NecUpd89041Siu::SetInterruptLine(bool pending) { comm_->SetModemLevel(pending); }

}
