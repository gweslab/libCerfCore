#include "casio_companion_pwm.h"

#include <cerfcore/state/state_stream.h>

namespace cerfcore {

namespace {

constexpr uint32_t kOffEnable0 = 0x00u;
constexpr uint32_t kOffConfig  = 0x04u;
constexpr uint32_t kOffPeriod0 = 0x08u;
constexpr uint32_t kOffDuty0   = 0x0Cu;
constexpr uint32_t kOffEnable1 = 0x14u;
constexpr uint32_t kOffPeriod1 = 0x18u;
constexpr uint32_t kOffDuty1   = 0x1Cu;
constexpr uint32_t kOffEnable2 = 0x20u;
constexpr uint32_t kOffPeriod2 = 0x24u;
constexpr uint32_t kOffDuty2   = 0x28u;

constexpr uint32_t kEnableMask        = 0x1u;
constexpr uint32_t kCountMask         = 0xFFFFu;
constexpr uint32_t kConfigChannel0    = 0x00Fu;
constexpr uint32_t kConfigChannel2    = 0xF00u;
constexpr uint32_t kConfigModeMax     = 0x2u;
constexpr uint32_t kConfigChannel2Pwm = 0x200u;
constexpr uint32_t kShortPeriodMax    = 0x1u;
constexpr uint32_t kShortPeriodDuty   = 0xFFFFFFFFu;

}

void CasioCompanionPwm::PowerOn() {
    for (uint32_t ch = 0; ch < kBaseChannels; ++ch) {
        enable_[ch] = 0;
        period_[ch] = 0;
        duty_[ch]   = 0;
    }
    config_  = 0;
    enable2_ = 0;
    period2_ = 0;
    duty2_   = 0;
}

template <class Self>
auto* CasioCompanionPwm::FieldOf(Self& self, uint32_t bank_off) {
    decltype(&self.config_) none = nullptr;
    const bool channel2 = self.channels_ == Channels::kThree;
    switch (bank_off) {
        case kOffEnable0: return &self.enable_[0];
        case kOffConfig:  return &self.config_;
        case kOffPeriod0: return &self.period_[0];
        case kOffDuty0:   return &self.duty_[0];
        case kOffEnable1: return &self.enable_[1];
        case kOffPeriod1: return &self.period_[1];
        case kOffDuty1:   return &self.duty_[1];
        case kOffEnable2: return channel2 ? &self.enable2_ : none;
        case kOffPeriod2: return channel2 ? &self.period2_ : none;
        case kOffDuty2:   return channel2 ? &self.duty2_ : none;
        default:          return none;
    }
}

bool CasioCompanionPwm::Readable(uint32_t bank_off) {
    switch (bank_off) {
        case kOffEnable0: case kOffConfig: case kOffPeriod0: case kOffDuty0: case kOffEnable1: return true;
        default: return false;
    }
}

bool CasioCompanionPwm::ConfigAccepted(uint32_t value) const {
    const uint32_t channel2 = channels_ == Channels::kThree ? kConfigChannel2 : 0u;
    if ((value & ~(kConfigChannel0 | channel2)) != 0u) return false;
    if ((value & kConfigChannel0) > kConfigModeMax) return false;
    const uint32_t mode2 = value & kConfigChannel2;
    return mode2 == 0u || mode2 == kConfigChannel2Pwm;
}

CasioCompanionPwm::Access CasioCompanionPwm::Read(uint32_t companion_off, uint32_t& out) const {
    if (!Owns(companion_off)) return Access::kNotMine;
    const uint32_t  bank_off = companion_off - kBlockOffset;
    const uint32_t* field    = FieldOf(*this, bank_off);
    if (!field || !Readable(bank_off)) return Access::kRejected;
    out = *field;
    return Access::kHandled;
}

CasioCompanionPwm::Access CasioCompanionPwm::Write(uint32_t companion_off, uint32_t value) {
    if (!Owns(companion_off)) return Access::kNotMine;
    const uint32_t bank_off = companion_off - kBlockOffset;
    uint32_t*      field    = FieldOf(*this, bank_off);
    if (!field) return Access::kRejected;
    switch (bank_off) {
        case kOffEnable0:
        case kOffEnable1:
        case kOffEnable2:
            if (value & ~kEnableMask) return Access::kRejected;
            break;
        case kOffConfig:
            if (!ConfigAccepted(value)) return Access::kRejected;
            break;
        case kOffDuty2:
            if (value == kShortPeriodDuty && period2_ <= kShortPeriodMax) break;
            if (value & ~kCountMask) return Access::kRejected;
            break;
        default:
            if (value & ~kCountMask) return Access::kRejected;
            break;
    }
    *field = value;
    return Access::kHandled;
}

void CasioCompanionPwm::SaveState(StateWriter& w) const {
    w.Write("pwm_enable", enable_);
    w.Write("pwm_period", period_);
    w.Write("pwm_duty", duty_);
    w.Write("pwm_config", config_);
    if (channels_ != Channels::kThree) return;
    w.Write("pwm_enable2", enable2_);
    w.Write("pwm_period2", period2_);
    w.Write("pwm_duty2", duty2_);
}

void CasioCompanionPwm::RestoreState(StateReader& r) {
    r.Read("pwm_enable", enable_);
    r.Read("pwm_period", period_);
    r.Read("pwm_duty", duty_);
    r.Read("pwm_config", config_);
    if (channels_ != Channels::kThree) return;
    r.Read("pwm_enable2", enable2_);
    r.Read("pwm_period2", period2_);
    r.Read("pwm_duty2", duty2_);
}

}
