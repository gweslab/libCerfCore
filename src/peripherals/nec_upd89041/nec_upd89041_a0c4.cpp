#include "nec_upd89041_a0c4.h"

#include "nec_upd89041_kj_reset.h"
#include <cerfcore/core/log.h>

namespace cerfcore {

REGISTER_SERVICE(NecUpd89041A0c4);

void NecUpd89041A0c4::SaveState(StateWriter& w) {
    NecUpd89041Unit::SaveState(w);
    emu_.Get<NecUpd89041KjReset>().SaveState(w);
}

void NecUpd89041A0c4::RestoreState(StateReader& r) {
    NecUpd89041Unit::RestoreState(r);
    emu_.Get<NecUpd89041KjReset>().RestoreState(r);
}

bool NecUpd89041A0c4::OnSignal(CasioCompanionA0c4Registers::Access result) {
    if (result != CasioCompanionA0c4Registers::Access::kWarmReset) return false;
    LOG(SocReset, "[KJ] guest reset request: A0C4 7, A0C8 10\n");
    emu_.Get<NecUpd89041KjReset>().Deliver();
    return true;
}

}
