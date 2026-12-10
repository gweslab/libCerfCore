#include <cerfcore/socs/guest_cpu_reset.h>

#include <cerfcore/boot/guest_cold_boot.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/core/log.h>
#include <cerfcore/host/guest_deep_sleep.h>
#include <cerfcore/host/guest_power_notifier.h>
#include <cerfcore/state/emulation_freeze.h>
#include "../execution/engine_bridge.h"
#include "reset_switch.h"

#include <cerfengine/unwind_rollback.h>

namespace cerfcore {

REGISTER_SERVICE(GuestCpuReset);

void GuestCpuReset::SetCauseLatch(ResetCauseLatch* latch) {
    if (latch_ != nullptr) {
        emu_.Get<Fatal>().Die("GuestCpuReset: second ResetCauseLatch registered - "
                              "one SoC owns the reset-cause register; two implementers "
                              "mean a ShouldRegister gate is wrong");
    }
    latch_ = latch;
}

void GuestCpuReset::SoftReset() {
    if (auto* reset_switch = emu_.TryGet<ResetSwitch>()) reset_switch->Press();
    else                                                 WarmReset();
}

void GuestCpuReset::WarmResetFromHost() {
    auto frozen = emu_.Get<EmulationFreeze>().WorkerSection();
    SoftReset();
}

void GuestCpuReset::Request(ResetLineKind kind) {
    pending_kind_.store(kind, std::memory_order_release);
    emu_.Get<EngineBridge>().Guest().SetResetPending(false);
}

void GuestCpuReset::WarmReset() {
    if (latch_) latch_->LatchWarmReset();
    Request(ResetLineKind::Other);
}

/* "When the RTCRST# signal is asserted, the PMU resets all peripheral units including the
   RTC unit" (VR4102 UM 15.1.1(1); Table 15-1 "RTC reset" row: RTC = Reset). The RTC-and-PMU
   exemption is the RSTSW row's (UM 15.1.1(2)). */
void GuestCpuReset::ColdReset() {
    if (latch_) latch_->LatchColdReset();
    Request(ResetLineKind::Rtc);
}

void GuestCpuReset::ColdResetReportingWarm() {
    report_warm_pending_.store(true, std::memory_order_release);
    Request(ResetLineKind::Rtc);
}

void GuestCpuReset::WatchdogReset() {
    if (latch_) latch_->LatchWatchdogReset();
    Request(ResetLineKind::Watchdog);
}

void GuestCpuReset::ResetWithLatchedCause(ResetLineKind kind) {
    Request(kind);
}

bool GuestCpuReset::PowerOnReset(ResetLineKind kind) const {
    return kind == ResetLineKind::Rtc || (latch_ != nullptr && latch_->CpuTookPowerOnReset());
}

void GuestCpuReset::RegisterResetListener(std::function<void(ResetLineKind)> fn) {
    reset_listeners_.Add(std::move(fn));
}

void GuestCpuReset::RegisterResetReleaseListener(std::function<void()> fn) {
    release_listeners_.Add(std::move(fn));
}

void GuestCpuReset::SetPendingResume(bool is_resume) {
    pending_is_resume_.store(is_resume, std::memory_order_release);
}

void GuestCpuReset::SaveState(StateWriter& w) const {
    w.Write<uint32_t>("pending_kind", static_cast<uint32_t>(pending_kind_.load(std::memory_order_acquire)));
    w.Write<uint8_t>("pending_is_resume", pending_is_resume_.load(std::memory_order_acquire) ? 1u : 0u);
}

void GuestCpuReset::RestoreState(StateReader& r) {
    uint32_t kind = 0;
    r.Read("pending_kind", kind);
    if (kind != static_cast<uint32_t>(ResetLineKind::Rtc) &&
        kind != static_cast<uint32_t>(ResetLineKind::Other) &&
        kind != static_cast<uint32_t>(ResetLineKind::Watchdog))
        r.Reject("reset kind %u is not a ResetLineKind", kind);
    pending_kind_.store(static_cast<ResetLineKind>(kind), std::memory_order_release);
    uint8_t resume = 0;
    r.Read("pending_is_resume", resume);
    pending_is_resume_.store(resume != 0, std::memory_order_release);
}

void GuestCpuReset::OnResetDelivered() {
    const ResetLineKind kind =
        pending_kind_.exchange(ResetLineKind::Other, std::memory_order_acq_rel);
    const bool resume_requested = pending_is_resume_.exchange(false, std::memory_order_acq_rel);
    // A state restore can request a wake after a hardware reset has been queued.
    delivered_is_resume_ = resume_requested && kind == ResetLineKind::Other;
    if (resume_requested && !delivered_is_resume_)
        emu_.Get<GuestDeepSleep>().ClearWakeCause();
    delivering_kind_.store(kind, std::memory_order_release);
    delivering_.store(true, std::memory_order_release);
    delivered_reported_warm_ = report_warm_pending_.exchange(false, std::memory_order_acq_rel);
    cerfengine::UnwindRollback still_pending([this, kind] {
        pending_kind_.store(kind, std::memory_order_release);
        pending_is_resume_.store(delivered_is_resume_, std::memory_order_release);
        report_warm_pending_.store(delivered_reported_warm_, std::memory_order_release);
    });
    line_held_ = true;
    reset_listeners_.Call(kind);
    if (delivered_reported_warm_ && latch_) latch_->ReportOnlyWarmReset();
    emu_.Get<GuestColdBoot>().ExecuteIfPending();
    line_held_ = false;
    release_listeners_.Call();
    emu_.Get<GuestPowerNotifier>().NotifyResetReleased();
    still_pending.Commit();
    delivering_.store(false, std::memory_order_release);
}

}
