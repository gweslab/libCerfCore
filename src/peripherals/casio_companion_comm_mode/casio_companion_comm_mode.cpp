#include "casio_companion_comm_mode.h"

#include <cerfcore/state/state_stream.h>

namespace cerfcore {

namespace {

constexpr uint32_t kOffDockControl = 0x8000u;
constexpr uint32_t kOffPendingMask = 0x8004u;
constexpr uint32_t kOffDockSocket  = 0x8010u;
constexpr uint32_t kOffWord14      = 0x8014u;
constexpr uint32_t kOffWord18      = 0x8018u;

constexpr uint32_t kDockControlBits = 0xFF1Fu;
constexpr uint32_t kMaskBits        = 0x1700u;
constexpr uint32_t kAckBits         = 0x0011u;
constexpr uint32_t kWord14Bits      = 0x0001u;
constexpr uint32_t kDockSocketBits  = 0x001Fu;
constexpr uint32_t kPendingSocket   = 0x0001u;
constexpr uint32_t kPendingModem    = 0x0010u;
constexpr uint32_t kMaskShift       = 8u;

}

void CasioCompanionCommMode::PowerOn() {
    dock_control_ = 0u;
    mask_.store(0u, std::memory_order_release);
    word14_ = 0u;
    socket_changed_.store(false, std::memory_order_release);
}

void CasioCompanionCommMode::SetDockSocket(uint32_t socket) {
    if (dock_socket_.exchange(socket & kDockSocketBits, std::memory_order_acq_rel) == (socket & kDockSocketBits)) return;
    socket_changed_.store(true, std::memory_order_release);
}

uint32_t CasioCompanionCommMode::Pending() const {
    const uint32_t modem  = modem_level_.load(std::memory_order_acquire) ? kPendingModem : 0u;
    const uint32_t socket = socket_changed_.load(std::memory_order_acquire) ? kPendingSocket : 0u;
    return modem | socket;
}

bool CasioCompanionCommMode::IrqPending() const {
    return (Pending() & (mask_.load(std::memory_order_acquire) >> kMaskShift)) != 0u;
}

CasioCompanionCommMode::Access CasioCompanionCommMode::Read(uint32_t companion_off, uint32_t& out) const {
    if (!Owns(companion_off)) return Access::kNotMine;
    switch (companion_off) {
        case kOffDockControl: out = dock_control_;    return Access::kHandled;
        case kOffPendingMask: out = mask_.load(std::memory_order_acquire) | Pending(); return Access::kHandled;
        case kOffDockSocket:  out = dock_socket_.load(std::memory_order_acquire); return Access::kHandled;
        case kOffWord14:      out = word14_;          return Access::kHandled;
        case kOffWord18:      out = 0u;               return Access::kHandled;
        default:              return Access::kRejected;
    }
}

CasioCompanionCommMode::Access CasioCompanionCommMode::Write(uint32_t companion_off, uint32_t value) {
    if (!Owns(companion_off)) return Access::kNotMine;
    switch (companion_off) {
        case kOffDockControl:
            if ((value & ~kDockControlBits) != 0u) return Access::kRejected;
            dock_control_ = value;
            return Access::kHandled;
        case kOffPendingMask:
            if ((value & ~(kMaskBits | kAckBits)) != 0u) return Access::kRejected;
            mask_.store(value & kMaskBits, std::memory_order_release);
            if ((value & kPendingSocket) != 0u) socket_changed_.store(false, std::memory_order_release);
            return Access::kHandled;
        case kOffWord14:
            if ((value & ~kWord14Bits) != 0u) return Access::kRejected;
            word14_ = value;
            return Access::kHandled;
        case kOffWord18:
            return value == 0u ? Access::kHandled : Access::kRejected;
        default:
            return Access::kRejected;
    }
}

void CasioCompanionCommMode::SaveState(StateWriter& w) const {
    w.Write("comm_dock_control", dock_control_);
    w.Write("comm_mask", mask_.load(std::memory_order_acquire));
    w.Write("comm_word14", word14_);
    w.Write("comm_dock_socket", dock_socket_.load(std::memory_order_acquire));
    w.Write("comm_socket_changed", socket_changed_.load(std::memory_order_acquire));
}

void CasioCompanionCommMode::RestoreState(StateReader& r) {
    uint32_t mask    = 0u;
    uint32_t socket  = 0u;
    bool     changed = false;
    r.Read("comm_dock_control", dock_control_);
    r.Read("comm_mask", mask);
    mask_.store(mask, std::memory_order_release);
    r.Read("comm_word14", word14_);
    r.Read("comm_dock_socket", socket);
    r.Read("comm_socket_changed", changed);
    dock_socket_.store(socket, std::memory_order_release);
    socket_changed_.store(changed, std::memory_order_release);
}

}
