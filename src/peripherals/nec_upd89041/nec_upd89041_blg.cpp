#include "nec_upd89041_blg.h"

#include "nec_upd89041_clock_gates.h"

namespace cerfcore {

REGISTER_SERVICE(NecUpd89041Blg);

namespace {

constexpr uint32_t kOffBlgGate = 0x1128u;

}

void NecUpd89041Blg::OnReady() {
    NecUpd89041Unit::OnReady();
    gates_ = &emu_.Get<NecUpd89041ClockGates>();
    gates_->AddChangeListener([this] { outputs_.Call(); });
}

void NecUpd89041Blg::RestoreState(StateReader& r) {
    restores_.Call();
    NecUpd89041Unit::RestoreState(r);
}

CasioCompanionPwm::Output NecUpd89041Blg::BuzzerOutput() const {
    CasioCompanionPwm::Output out = unit_.Channel2();
    out.enabled                   = out.enabled && gates_->GateOn(kOffBlgGate);
    return out;
}

}
