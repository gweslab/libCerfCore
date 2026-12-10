#include "nec_upd89041_kj_reset.h"

#include "../../core/board_parts.h"
#include "nec_upd89041_part_id.h"
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/log.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/state_stream.h>

namespace cerfcore {

REGISTER_SERVICE(NecUpd89041KjReset);

bool NecUpd89041KjReset::ShouldRegister() { return emu_.Get<BoardParts>().Has(PartId::NecUpd89041); }

void NecUpd89041KjReset::OnReady() {
    emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind) {
        if (pending_.exchange(false, std::memory_order_acq_rel)) listeners_.Call();
    });
}

void NecUpd89041KjReset::Deliver() {
    LOG(SocReset, "[KJ] companion and CPU warm reset\n");
    pending_.store(true, std::memory_order_release);
    emu_.Get<GuestCpuReset>().WarmReset();
}

void NecUpd89041KjReset::SaveState(StateWriter& w) const {
    w.Write<uint32_t>("kj_reset_pending", pending_.load(std::memory_order_acquire) ? 1u : 0u);
}

void NecUpd89041KjReset::RestoreState(StateReader& r) {
    uint32_t pending = 0u;
    r.Read("kj_reset_pending", pending);
    pending_.store(pending != 0u, std::memory_order_release);
}

}
