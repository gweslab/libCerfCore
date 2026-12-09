#include "nec_upd89041_comm_mode.h"

namespace cerfcore {

REGISTER_SERVICE(NecUpd89041CommMode);

void NecUpd89041CommMode::SetModemLevel(bool level) {
    unit_.SetModemLevel(level);
    Changed();
}

void NecUpd89041CommMode::SetDockSocket(uint32_t socket) {
    unit_.SetDockSocket(socket);
    Changed();
}

}
