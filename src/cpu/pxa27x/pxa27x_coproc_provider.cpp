#include "../xscale/xscale_coproc_provider_base.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/hibernation.h>
#include <cerfcore/state/state_stream.h>
#include "../../execution/guest_cycle_clock.h"
#include "../../socs/irq_controller.h"
#include "../../socs/pxa27x/pxa270_id.h"
#include "../../socs/pxa27x/pxa27x_clock_manager.h"
#include "../../socs/pxa27x/pxa27x_power_manager.h"

#include <array>

namespace cerfcore {

namespace {

using cerfengine::ArmCoprocAccess;
using cerfengine::ArmCoprocDecision;
using A = cerfengine::ArmCoprocAction;
using C = cerfengine::ArmCoprocCase;

uint32_t CparGate(uint32_t cp_num) {
    return cp_num > 13u ? 0u : (1u << cp_num);
}

// XScale Core Developer's Manual §8.3 (XSC2).
constexpr uint32_t kMonitorId = 0x14000000u;
constexpr uint32_t kMonitorEnable = 1u << 0;
constexpr uint32_t kResetEventCounters = 1u << 1;
constexpr uint32_t kResetCycleCounter = 1u << 2;
constexpr uint32_t kDivideCycles = 1u << 3;
constexpr uint32_t kMonitorControlMask = kMonitorEnable | kDivideCycles;
constexpr uint32_t kMonitorCounterMask = 0x1Fu;
constexpr uint32_t kCycleOverflow = 1u;
constexpr uint64_t kCounterWrap = 1ull << 32;
constexpr uint64_t kDivider = 64;
constexpr int kMonitorInterrupt = 12;  // PXA27x Developer's Manual Table 25-2.

class Pxa27xCoprocProvider : public XscaleCoprocProviderBase {
public:
    using XscaleCoprocProviderBase::XscaleCoprocProviderBase;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetSocId() == SocId::Pxa270;
    }

    void OnReady() override {
        XscaleCoprocProviderBase::OnReady();
        clock_ = &emu_.Get<GuestCycleClock>();
        wrap_event_ = clock_->Add([this] {
            SyncCycleCounter();
            RearmCounter();
            UpdateMonitorIrq();
        });
        clock_->RegisterIdleListener([this] {
            if (!counting_) return;
            SyncCycleCounter();
            RearmCounter();
            UpdateMonitorIrq();
        });
        clock_->RegisterIdleExitListener([this] { RearmCounter(); });
        emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind) { ResetMonitor(); });
        emu_.Get<Hibernation>().RegisterPostRestoreListener([this] {
            RearmCounter();
            UpdateMonitorIrq(true);
        });
    }

    void SaveState(StateWriter& w) const override {
        const uint64_t elapsed = ElapsedCycleTicks();
        const uint64_t count = cycle_count_ + elapsed / CycleDivider();
        w.Write("xsc2_pmnc", monitor_control_);
        w.Write("xsc2_inten", interrupt_enable_);
        w.Write<uint32_t>("xsc2_flag", overflow_ | (count >= kCounterWrap ? kCycleOverflow : 0u));
        w.Write<uint32_t>("xsc2_ccnt", static_cast<uint32_t>(count));
        w.Write<uint32_t>("xsc2_ccnt_phase", static_cast<uint32_t>(elapsed % CycleDivider()));
        w.Write("xsc2_evtsel", event_select_);
        w.Write("xsc2_pmn", event_count_);
    }

    void RestoreState(StateReader& r) override {
        if (r.Remaining() == 0u) {
            ResetMonitor();
            return;
        }
        r.Read("xsc2_pmnc", monitor_control_);
        r.Read("xsc2_inten", interrupt_enable_);
        r.Read("xsc2_flag", overflow_);
        r.Read("xsc2_ccnt", cycle_count_);
        r.Read("xsc2_ccnt_phase", divider_phase_);
        r.Read("xsc2_evtsel", event_select_);
        r.Read("xsc2_pmn", event_count_);
        if ((monitor_control_ & ~kMonitorControlMask) != 0u
            || ((interrupt_enable_ | overflow_) & ~kMonitorCounterMask) != 0u
            || divider_phase_ >= CycleDivider()) {
            r.Reject("invalid XScale performance monitor state");
        }
    }

protected:
    ArmCoprocDecision RegisterTransfer(const ArmCoprocAccess& a) override {
        if (a.cp_num == 14u && a.opc1 == 0u && a.opc2 == 0u) {
            if (a.crm == 1u) {
                switch (a.crn) {
                case 0: return MonitorAccess(a, &ReadMonitorControl, &WriteMonitorControl);
                case 1: return MonitorAccess(a, &ReadCycleCounter, &WriteCycleCounter);
                case 4: return MonitorAccess(a, &ReadInterruptEnable, &WriteInterruptEnable);
                case 5: return MonitorAccess(a, &ReadOverflow, &WriteOverflow);
                case 8: return {.action = A::kRegister, .reg = &event_select_};
                }
            }
            // PMN registers retain their programmed values. Cache and pipeline
            // events are unavailable in the current CPU model.
            if (a.crm == 2u && a.crn < event_count_.size())
                return {.action = A::kRegister, .reg = &event_count_[a.crn]};
        }
        return XscaleCoprocProviderBase::RegisterTransfer(a);
    }

    ArmCoprocDecision PwrmodeWrite() override {
        return {.action     = A::kWriteValueSwitch,
                .context    = this,
                .case_count = 4u,
                .cases      = {{1u, C::kWaitForInterrupt},
                               {3u, C::kHook, &XscaleCoprocProviderBase::EnterDeepSleepHook},
                               {8u, C::kHook, &Pxa27xCoprocProvider::VoltageChangeHook},
                               {0u, C::kContinue}}};
    }

    ArmCoprocDecision UnhandledCoprocessor(const ArmCoprocAccess& a) override {
        return {.action = A::kUnimplemented, .gate_mask = CparGate(a.cp_num)};
    }

    static void CERFENGINE_FASTCALL VoltageChangeHook(void* self) {
        static_cast<Pxa27xCoprocProvider*>(self)->emu_.Get<Pxa27xPowerManager>().StartVoltageChange();
    }

    ArmCoprocDecision ClkcfgTransfer(const ArmCoprocAccess& a) override {
        Pxa27xClockManager* clocks = &emu_.Get<Pxa27xClockManager>();
        if (a.read) {
            return {.action = A::kReadCallback, .context = clocks,
                    .read = &Pxa27xClockManager::ReadClkcfgHelper};
        }
        return {.action = A::kWriteCallback, .context = clocks,
                .write = &Pxa27xClockManager::WriteClkcfgHelper};
    }

private:
    ArmCoprocDecision MonitorAccess(const ArmCoprocAccess& a, cerfengine::ArmCoprocRead read,
                                   cerfengine::ArmCoprocWrite write) {
        if (a.read) return {.action = A::kReadCallback, .context = this, .read = read};
        return {.action = A::kWriteCallback, .context = this, .write = write};
    }

    uint64_t CycleDivider() const {
        return (monitor_control_ & kDivideCycles) != 0u ? kDivider : 1u;
    }

    uint64_t ElapsedCycleTicks() const {
        return divider_phase_ + (counting_ ? clock_->Cycles() - cycle_anchor_ : 0u);
    }

    void SyncCycleCounter() {
        const uint64_t elapsed = ElapsedCycleTicks();
        const uint64_t count = cycle_count_ + elapsed / CycleDivider();
        if (count >= kCounterWrap) overflow_ |= kCycleOverflow;
        cycle_count_ = static_cast<uint32_t>(count);
        divider_phase_ = static_cast<uint32_t>(elapsed % CycleDivider());
        cycle_anchor_ = clock_->Cycles();
    }

    void RearmCounter() {
        cycle_anchor_ = clock_->Cycles();
        counting_ = (monitor_control_ & kMonitorEnable) != 0u && !clock_->InIdle();
        if (counting_) {
            const uint64_t cycles_to_wrap = (kCounterWrap - cycle_count_) * CycleDivider() - divider_phase_;
            clock_->Arm(wrap_event_, cycle_anchor_ + cycles_to_wrap);
        } else {
            clock_->Disarm(wrap_event_);
        }
    }

    void UpdateMonitorIrq(bool force = false) {
        const bool level = (overflow_ & interrupt_enable_) != 0u;
        if (!force && level == monitor_irq_) return;
        monitor_irq_ = level;
        auto& intc = emu_.Get<IrqController>();
        if (level) intc.AssertIrq(kMonitorInterrupt);
        else intc.DeAssertIrq(kMonitorInterrupt);
    }

    void ResetMonitor() {
        monitor_control_ = 0;
        interrupt_enable_ = 0;
        overflow_ = 0;
        cycle_count_ = 0;
        divider_phase_ = 0;
        event_select_ = 0xFFFFFFFFu;
        event_count_.fill(0);
        RearmCounter();
        UpdateMonitorIrq();
    }

    static uint32_t CERFENGINE_FASTCALL ReadMonitorControl(void* self) {
        return kMonitorId | static_cast<Pxa27xCoprocProvider*>(self)->monitor_control_;
    }

    static void CERFENGINE_FASTCALL WriteMonitorControl(void* self, uint32_t value) {
        auto& pmu = *static_cast<Pxa27xCoprocProvider*>(self);
        pmu.SyncCycleCounter();
        if ((value & kResetCycleCounter) != 0u) pmu.cycle_count_ = 0;
        if (((value ^ pmu.monitor_control_) & kDivideCycles) != 0u
            || (value & kResetCycleCounter) != 0u) pmu.divider_phase_ = 0;
        if ((value & kResetEventCounters) != 0u) pmu.event_count_.fill(0);
        pmu.monitor_control_ = value & kMonitorControlMask;
        pmu.RearmCounter();
        pmu.UpdateMonitorIrq();
    }

    static uint32_t CERFENGINE_FASTCALL ReadCycleCounter(void* self) {
        auto& pmu = *static_cast<Pxa27xCoprocProvider*>(self);
        pmu.SyncCycleCounter();
        pmu.UpdateMonitorIrq();
        return pmu.cycle_count_;
    }

    static void CERFENGINE_FASTCALL WriteCycleCounter(void* self, uint32_t value) {
        auto& pmu = *static_cast<Pxa27xCoprocProvider*>(self);
        pmu.SyncCycleCounter();
        pmu.cycle_count_ = value;
        pmu.RearmCounter();
        pmu.UpdateMonitorIrq();
    }

    static uint32_t CERFENGINE_FASTCALL ReadInterruptEnable(void* self) {
        return static_cast<Pxa27xCoprocProvider*>(self)->interrupt_enable_;
    }

    static void CERFENGINE_FASTCALL WriteInterruptEnable(void* self, uint32_t value) {
        auto& pmu = *static_cast<Pxa27xCoprocProvider*>(self);
        pmu.SyncCycleCounter();
        pmu.interrupt_enable_ = value & kMonitorCounterMask;
        pmu.UpdateMonitorIrq();
    }

    static uint32_t CERFENGINE_FASTCALL ReadOverflow(void* self) {
        auto& pmu = *static_cast<Pxa27xCoprocProvider*>(self);
        pmu.SyncCycleCounter();
        pmu.UpdateMonitorIrq();
        return pmu.overflow_;
    }

    static void CERFENGINE_FASTCALL WriteOverflow(void* self, uint32_t value) {
        auto& pmu = *static_cast<Pxa27xCoprocProvider*>(self);
        pmu.SyncCycleCounter();
        pmu.overflow_ &= ~value;
        pmu.UpdateMonitorIrq();
    }

    GuestCycleClock* clock_ = nullptr;
    GuestCycleClock::Event* wrap_event_ = nullptr;
    uint64_t cycle_anchor_ = 0;
    uint32_t monitor_control_ = 0;
    uint32_t interrupt_enable_ = 0;
    uint32_t overflow_ = 0;
    uint32_t cycle_count_ = 0;
    uint32_t divider_phase_ = 0;
    uint32_t event_select_ = 0xFFFFFFFFu;
    std::array<uint32_t, 4> event_count_{};
    bool counting_ = false;
    bool monitor_irq_ = false;
};

}

REGISTER_SERVICE_AS(Pxa27xCoprocProvider, ArmCoprocProvider);

}
