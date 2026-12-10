#pragma once

#include "vr41xx_pmu_impl.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include "../../execution/engine_bridge.h"
#include <cerfengine/mips/mips_interrupt_channel.h>
#include "vr41xx_div_mode_clock_state.h"

#include <cstdint>
#include <string_view>

namespace cerfcore {

inline constexpr cerf_vr41xx_pmu_detail::Vr41xxPmuModel kVr4122LayoutPmuModel = {
    0x0F0000C0u,
    0x40u,
    0xFB3Bu,
    0x00C0u,
    0x0010u,
    0xFF8Cu,
    0x0002u,
    0x8802u,
    0x3FFFu,
    0x2C00u,
    0x0008u,
    0x0010u,
    0u,
    0x0071u,
    0xFFFFu,
    0u,
    true,
};

inline constexpr cerf_vr41xx_pmu_detail::Vr41xxPmu2Model kVr4122LayoutPmu2Model = {
    .int2_w1c           = 0xF000u,
    .int2_write_zero    = 0x0FFFu,
    .cnt2_writable      = 0xFF10u,
    .cnt2_write_zero    = 0x00EFu,
    .cnt2_held_on_reset = 0xFF00u,
    .cnt2_soft_reset    = 0x0010u,
};

template <const std::string_view& Soc, bool kIntrClkDiv = false>
class Vr4122LayoutPmu
    : public cerf_vr41xx_pmu_detail::Vr41xxPmuBase<Soc, kVr4122LayoutPmuModel, kVr4122LayoutPmu2Model> {
    using Base = cerf_vr41xx_pmu_detail::Vr41xxPmuBase<Soc, kVr4122LayoutPmuModel, kVr4122LayoutPmu2Model>;

public:
    using Base::Base;

    void OnReady() override {
        Base::OnReady();
        if constexpr (kIntrClkDiv) {
            this->emu_.template Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind kind) {
                if (kind == ResetLineKind::Rtc) intrclk_div_ = 0u;
            });
        }
        auto& channel =
            this->emu_.template Get<EngineBridge>().Engine().template Get<cerfengine::MipsInterruptChannel>();
        channel.RegisterSuspendListener([this, &channel] {
            if (!channel.Suspended() || (this->cntreg_.load(std::memory_order_acquire) & kCntPllOffEn) == 0u)
                return;
            this->emu_.template Get<Fatal>().Die("Vr4122LayoutPmu: SUSPEND entered with PMUCNTREG PLLOFFEN set "
                                                 "(Exsuspend); the PLL stop is not modeled");
        });
    }

    void LatchWatchdogReset() override {
        this->emu_.template Get<Fatal>().Die("Vr4122LayoutPmu::LatchWatchdogReset: the chip has no watchdog unit");
    }

    void SaveState(StateWriter& w) override {
        Base::SaveState(w);
        this->emu_.template Get<Vr41xxDivModeClockState>().SaveState(w);
        if constexpr (kIntrClkDiv) w.Write("intrclk_div", intrclk_div_);
    }

    void RestoreState(StateReader& r) override {
        Base::RestoreState(r);
        this->emu_.template Get<Vr41xxDivModeClockState>().RestoreState(r);
        if constexpr (kIntrClkDiv) r.Read("intrclk_div", intrclk_div_);
    }

protected:
    uint16_t ReadHalfExt(uint32_t addr) override {
        switch (addr - kVr4122LayoutPmuModel.base) {
            case cerf_vr41xx_pmu_detail::kOffWaitReg: return this->waitreg_;
            case kOffTclkDivReg: return this->emu_.template Get<Vr41xxDivModeClockState>().Pending();
            case kOffIntrClkDivReg:
                if constexpr (kIntrClkDiv) {
                    return intrclk_div_;
                } else {
                    return Base::ReadHalfExt(addr);
                }
            default: return Base::ReadHalfExt(addr);
        }
    }

    void WriteHalfExt(uint32_t addr, uint16_t value) override {
        switch (addr - kVr4122LayoutPmuModel.base) {
            case kOffTclkDivReg:
                if (const char* why = this->emu_.template Get<Vr41xxDivModeClockState>().WritePending(value)) {
                    this->HaltUnsupportedAccess(why, addr, value);
                }
                return;
            case kOffIntrClkDivReg:
                if constexpr (kIntrClkDiv) {
                    if ((value & kIntrClkDivMask) == kIntrClkDivReserved)
                        this->HaltUnsupportedAccess("PMUINTRCLKDIVREG IDIV = 11 (RFU)", addr, value);
                    intrclk_div_ = static_cast<uint16_t>(value & kIntrClkDivMask);
                } else {
                    Base::WriteHalfExt(addr, value);
                }
                return;
            default: Base::WriteHalfExt(addr, value); return;
        }
    }

private:
    static constexpr uint16_t kCntPllOffEn         = 0x0008u;
    static constexpr uint32_t kOffTclkDivReg       = 0x0Cu;
    static constexpr uint32_t kOffIntrClkDivReg    = 0x0Eu;
    static constexpr uint16_t kIntrClkDivMask      = 0x0003u;
    static constexpr uint16_t kIntrClkDivReserved  = 0x0003u;

    uint16_t intrclk_div_ = 0u;
};

}
