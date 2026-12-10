#include "casio_companion_keys.h"

#include <cerfcore/state/state_stream.h>
#include "../../boards/casio_key_word.h"

#include <utility>

namespace cerfcore {

namespace {

constexpr uint32_t kOffEnable    = 0xA040u;
constexpr uint32_t kOffWakeLatch = 0xA042u;
constexpr uint32_t kOffHeld      = 0xA044u;
constexpr uint32_t kOffCfgLo     = 0xA060u;
constexpr uint32_t kOffCfgHi     = 0xA07Eu;
constexpr uint16_t kButtonMask   = 0x9EFFu;
constexpr uint16_t kCfgArm       = 0x0001u;
constexpr uint16_t kCfgWritable  = 0x003Du;
constexpr uint16_t kCfgStored    = 0x000Du;

bool IsCfg(uint32_t off) {
    return off >= kOffCfgLo && off <= kOffCfgHi && (off & 1u) == 0u;
}

}

void CasioCompanionKeys::Init(CasioKeyWord& word, std::function<void()> on_status_change) {
    word_             = &word;
    on_status_change_ = std::move(on_status_change);
    word.RegisterPressListener([this](uint16_t pressed) {
        LatchWake(pressed);
        on_status_change_();
    });
}

void CasioCompanionKeys::PowerOn() {
    enable_.store(0, std::memory_order_release);
    latch_.store(0, std::memory_order_release);
    ResetConfigBank();
}

void CasioCompanionKeys::ResetConfigBank() {
    for (std::atomic<uint16_t>& c : cfg_) c.store(0, std::memory_order_release);
}

CasioCompanionKeys::Access CasioCompanionKeys::Read(uint32_t companion_off, uint32_t& out) const {
    if (!Owns(companion_off)) return Access::kNotMine;
    if (IsCfg(companion_off)) {
        out = cfg_[(companion_off - kOffCfgLo) / 2u].load(std::memory_order_acquire);
        return Access::kHandled;
    }
    switch (companion_off) {
        case kOffEnable:    out = enable_.load(std::memory_order_acquire); return Access::kHandled;
        case kOffWakeLatch: out = latch_.load(std::memory_order_acquire);  return Access::kHandled;
        case kOffHeld:      out = word_->Held();                           return Access::kHandled;
        default:            return Access::kRejected;
    }
}

CasioCompanionKeys::Access CasioCompanionKeys::Write(uint32_t companion_off, uint16_t value) {
    if (!Owns(companion_off)) return Access::kNotMine;
    if (IsCfg(companion_off)) {
        const uint32_t bit = (companion_off - kOffCfgLo) / 2u;
        if ((value & ~kCfgWritable) != 0u) return Access::kRejected;
        cfg_[bit].store(static_cast<uint16_t>(value & kCfgStored), std::memory_order_release);
        if ((value & kCfgArm) != 0u)
            latch_.fetch_and(static_cast<uint16_t>(~(1u << bit)), std::memory_order_acq_rel);
        return Access::kHandled;
    }
    if (companion_off != kOffEnable) return Access::kRejected;
    enable_.store(value, std::memory_order_release);
    on_status_change_();
    return Access::kHandled;
}

void CasioCompanionKeys::LatchWake(uint16_t bits) {
    latch_.fetch_or(static_cast<uint16_t>(bits & ArmedMask()), std::memory_order_acq_rel);
}

bool CasioCompanionKeys::IrqPending() const {
    return (word_->Held() & enable_.load(std::memory_order_acquire) & kButtonMask) != 0u;
}

uint16_t CasioCompanionKeys::ArmedMask() const {
    uint16_t mask = 0;
    for (uint32_t bit = 0; bit < 16u; ++bit) {
        if ((cfg_[bit].load(std::memory_order_acquire) & kCfgArm) != 0u)
            mask = static_cast<uint16_t>(mask | (1u << bit));
    }
    return mask;
}

void CasioCompanionKeys::SaveState(StateWriter& w) const {
    w.Write("key_enable", enable_.load(std::memory_order_acquire));
    w.Write("key_wake_latch", latch_.load(std::memory_order_acquire));
    for (const std::atomic<uint16_t>& c : cfg_) w.Write("key_cfg", c.load(std::memory_order_acquire));
}

void CasioCompanionKeys::RestoreState(StateReader& r) {
    uint16_t v = 0;
    r.Read("key_enable", v);
    enable_.store(v, std::memory_order_release);
    r.Read("key_wake_latch", v);
    latch_.store(v, std::memory_order_release);
    for (std::atomic<uint16_t>& c : cfg_) {
        r.Read("key_cfg", v);
        c.store(v, std::memory_order_release);
    }
}

}
