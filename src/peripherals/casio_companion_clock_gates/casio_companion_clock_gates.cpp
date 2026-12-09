#include "casio_companion_clock_gates.h"

#include <cerfcore/state/state_stream.h>

namespace cerfcore {

namespace {

constexpr uint32_t kMirrorMask = 0x3Fu;
constexpr uint32_t kGateOn     = 1u;

}

uint32_t CasioCompanionClockGates::GateBit(uint32_t companion_off) {
    return 1u << (((companion_off - kBlockOffset) & kMirrorMask) / 4u);
}

CasioCompanionClockGates::Access CasioCompanionClockGates::Read(uint32_t companion_off, uint32_t& out) const {
    if (!Owns(companion_off)) return Access::kNotMine;
    if ((companion_off & 3u) != 0u) return Access::kRejected;
    out = GateOn(companion_off) ? kGateOn : 0u;
    return Access::kHandled;
}

CasioCompanionClockGates::Access CasioCompanionClockGates::Write(uint32_t companion_off, uint32_t value) {
    if (!Owns(companion_off)) return Access::kNotMine;
    if ((companion_off & 3u) != 0u || value > kGateOn) return Access::kRejected;
    const uint32_t bit = GateBit(companion_off);
    gates_             = value == kGateOn ? (gates_ | bit) : (gates_ & ~bit);
    return Access::kHandled;
}

void CasioCompanionClockGates::SaveState(StateWriter& w) const { w.Write("gates", gates_); }

void CasioCompanionClockGates::RestoreState(StateReader& r) { r.Read("gates", gates_); }

}
