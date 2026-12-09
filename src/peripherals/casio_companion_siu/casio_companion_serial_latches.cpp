#include "casio_companion_serial_latches.h"

#include <cerfcore/state/state_stream.h>

namespace cerfcore {

namespace {

constexpr uint32_t kOffA1C0  = 0xA1C0u;
constexpr uint32_t kOffA1C4  = 0xA1C4u;
constexpr uint16_t kA1C0Bits = 0x4u;
constexpr uint16_t kA1C4Bits = 0x2u;

}

void CasioCompanionSerialLatches::PowerOn() {
    a1c0_ = 0u;
    a1c4_ = 0u;
}

CasioCompanionSerialLatches::Access CasioCompanionSerialLatches::Read(uint32_t companion_off, uint32_t& out) const {
    if (!Owns(companion_off)) return Access::kNotMine;
    switch (companion_off) {
        case kOffA1C0: out = a1c0_; return Access::kHandled;
        case kOffA1C4: out = a1c4_; return Access::kHandled;
        default:       return Access::kRejected;
    }
}

CasioCompanionSerialLatches::Access CasioCompanionSerialLatches::Write(uint32_t companion_off, uint32_t value) {
    if (!Owns(companion_off)) return Access::kNotMine;
    switch (companion_off) {
        case kOffA1C0:
            if ((value & ~uint32_t{kA1C0Bits}) != 0u) return Access::kRejected;
            a1c0_ = static_cast<uint16_t>(value);
            return Access::kHandled;
        case kOffA1C4:
            if ((value & ~uint32_t{kA1C4Bits}) != 0u) return Access::kRejected;
            a1c4_ = static_cast<uint16_t>(value);
            return Access::kHandled;
        default:
            return Access::kRejected;
    }
}

void CasioCompanionSerialLatches::SaveState(StateWriter& w) const {
    w.Write("serial_a1c0", a1c0_);
    w.Write("serial_a1c4", a1c4_);
}

void CasioCompanionSerialLatches::RestoreState(StateReader& r) {
    r.Read("serial_a1c0", a1c0_);
    r.Read("serial_a1c4", a1c4_);
}

}
