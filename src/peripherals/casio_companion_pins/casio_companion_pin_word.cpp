#include "casio_companion_pin_word.h"

#include <cerfcore/state/state_stream.h>

namespace cerfcore {

namespace {

constexpr uint32_t kEdgeArms   = 0x03u;
constexpr uint32_t kMatchLevel = 0x04u;
constexpr uint32_t kEnable     = 0x08u;
constexpr uint32_t kRiseEvent  = 0x10u;
constexpr uint32_t kFallEvent  = 0x20u;
constexpr uint32_t kEvents     = kRiseEvent | kFallEvent;
constexpr uint32_t kLevel      = 0x40u;
constexpr uint32_t kControl    = kEdgeArms | kMatchLevel | kEnable;
constexpr uint32_t kAccepted   = kControl | kEvents | kLevel;
constexpr uint32_t kEventShift = 4u;

}

uint32_t CasioCompanionPinWord::Read() const {
    return stored_.load(std::memory_order_acquire) | (level_high_.load(std::memory_order_acquire) ? kLevel : 0u);
}

bool CasioCompanionPinWord::Write(uint32_t value) {
    if ((value & ~kAccepted) != 0u) return false;
    uint32_t old = stored_.load(std::memory_order_acquire);
    while (!stored_.compare_exchange_weak(old, (value & kControl) | (old & kEvents & ~value),
                                          std::memory_order_acq_rel)) {
    }
    return true;
}

bool CasioCompanionPinWord::Interrupt() const {
    const uint32_t stored = stored_.load(std::memory_order_acquire);
    const bool     high   = level_high_.load(std::memory_order_acquire);
    const bool     level  = (stored & kEnable) != 0u && ((stored & kMatchLevel) != 0u) == high;
    return level || ((stored >> kEventShift) & stored & kEdgeArms) != 0u;
}

void CasioCompanionPinWord::SetLevel(bool high) {
    if (level_high_.exchange(high, std::memory_order_acq_rel) == high) return;
    stored_.fetch_or(high ? kRiseEvent : kFallEvent, std::memory_order_acq_rel);
}

void CasioCompanionPinWord::SaveState(StateWriter& w, const char* name) const {
    w.Write(name, stored_.load(std::memory_order_acquire));
}

void CasioCompanionPinWord::RestoreState(StateReader& r, const char* name) {
    uint32_t stored = 0u;
    r.Read(name, stored);
    stored_.store(stored, std::memory_order_release);
}

}
