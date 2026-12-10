#pragma once

#include "../core/service.h"
#include "../state/state_stream.h"
#include "../core/callback_list.h"

#include <atomic>
#include <functional>

namespace cerfcore {

/* Implemented by the SoC peripheral owning the reset-cause register
   (e.g. SA-1110 RCSR). Non-Service so a Peripheral can implement it
   without a Service diamond; the implementer self-registers with
   GuestCpuReset from its OnReady. */
class ResetCauseLatch {
public:
    virtual ~ResetCauseLatch() = default;
    virtual void LatchWarmReset()     = 0;   /* CPU reset, RAM preserved */
    virtual void LatchColdReset()     = 0;   /* CPU reset, RAM lost */
    virtual void LatchWatchdogReset() = 0;   /* watchdog expiry */
    virtual void ReportOnlyWarmReset() = 0;
    virtual bool CpuTookPowerOnReset() const { return false; }
};

/* A register's reset value depends on which reset line drove it: the VR41xx register
   tables carry an "RTCRST" row and an "Other resets" row, and they differ (VR4102 UM
   23.2.3: LEDCNTREG RTCRST = 0x0002, other resets "Previous value is retained"). */
enum class ResetLineKind { Rtc, Other, Watchdog };

/* Routes CERF-initiated CPU resets through the SoC's reset-cause latch
   before pending the reset. On cause-tracking SoCs a causeless reset
   hangs the guest: the SA-1110 PPC2002 boot path reads RCSR==0 as
   "sleep exit" and resumes from a stale save block into an UND loop. */
class GuestCpuReset : public Service {
public:
    using Service::Service;

    /* OnReady-time only; at most one latch per emulator instance. */
    void SetCauseLatch(ResetCauseLatch* latch);

    void WarmReset();
    void SoftReset();
    void WarmResetFromHost();

    void ColdReset();

    void ColdResetReportingWarm();

    /* Any thread. SoC watchdog expiry (e.g. OSMR3 match with OWER.WME=1). */
    void WatchdogReset();

    void ResetWithLatchedCause(ResetLineKind kind);

    /* OnReady-time only. Listeners model devices wired to the board's
       reset line (RESET_OUT): they run at reset delivery on the JIT
       thread, for every delivered reset regardless of source. */
    void RegisterResetListener(std::function<void(ResetLineKind)> fn);
    void RegisterResetReleaseListener(std::function<void()> fn);

    void SetPendingResume(bool is_resume);

    void OnResetDelivered();

    bool PowerOnReset(ResetLineKind kind) const;

    bool DeliveredResetWasResume() const { return delivered_is_resume_; }
    bool DeliveredResetReportedWarm() const { return delivered_reported_warm_; }
    bool WarmReportPending() const { return report_warm_pending_.load(std::memory_order_acquire); }
    bool LineHeld() const { return line_held_; }
    bool Delivering() const { return delivering_.load(std::memory_order_acquire); }
    ResetLineKind DeliveringKind() const { return delivering_kind_.load(std::memory_order_acquire); }

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

private:
    void Request(ResetLineKind kind);

    ResetCauseLatch*                                latch_ = nullptr;
    std::atomic<bool>                               report_warm_pending_{false};
    CallbackList<ResetLineKind>                     reset_listeners_;
    CallbackList<>                                  release_listeners_;
    std::atomic<ResetLineKind>                      pending_kind_{ResetLineKind::Other};
    std::atomic<bool>                               pending_is_resume_{false};
    bool                                            delivered_is_resume_ = false;
    bool                                            delivered_reported_warm_ = false;
    bool                                            line_held_           = false;
    std::atomic<bool>                               delivering_{false};
    std::atomic<ResetLineKind>                      delivering_kind_{ResetLineKind::Other};
};

}
