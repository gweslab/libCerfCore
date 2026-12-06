#include <cerfcore/peripherals/peripheral_base.h>

#include <cerfcore/boards/board_context.h>
#include "pxa270_id.h"
#include "pxa27x_clock_manager.h"
#include "pxa27x_power_manager.h"
#include "pxa27x_wristwatch_alarm.h"
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/host/guest_deep_sleep.h>
#include "../../peripherals/peripheral_dispatcher.h"
#include "../../peripherals/rtc/rtc_host_sync.h"
#include <cerfcore/state/state_stream.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include "../intel_rtc_counter.h"
#include "../irq_controller.h"
#include "../pxa2xx/pxa2xx_intc.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>

namespace cerfcore {

namespace {

/* Intel PXA27x Developer's Manual 280000-001 Table 25-2 (page 25-5): "IP[31]
   Real-time clock RTC equals Alarm register", "IP[30] One Hz clock TIC
   occurred". */
constexpr uint32_t kIntcAlarmBit = 1u << 31;
constexpr uint32_t kIntcHzBit    = 1u << 30;

/* Table 21-6 (page 21-16): "31 R/W LCK", "25:16 R/W DEL", "15:0 R/W CK_DIV";
   §21.5.1: "The reset value of this register (0x0000_7FFF)". */
constexpr uint32_t kRttrLck   = 0x80000000u;
constexpr uint32_t kRttrReset = 0x00007FFFu;

/* §3.8.2.3 (page 3-99): OOK "switches the clock source to the RTC and power
   manager from the 13-MHz processor oscillator divided by 400 to the
   timekeeping oscillator." */
constexpr uint64_t kOscCrystalHz = 32768u;
constexpr uint64_t kOscDividedHz = 13000000u / 400u;

constexpr uint32_t kRtsrUnsupportedEnables = 0x0000DA00u;
constexpr uint32_t kRtsrLow          = 0x0000000Fu;
constexpr std::array<uint32_t, 2> kWristwatchStatusBits{1u << 4, 1u << 6};
constexpr uint32_t kWristwatchStatus = kWristwatchStatusBits[0] | kWristwatchStatusBits[1];
constexpr uint32_t kWristwatchEnable = kWristwatchStatus << 1;

/* Table 21-14 / 21-15 bit fields. */
constexpr uint32_t kRdcrMask = 0x007FFFFFu;
constexpr uint32_t kRycrMask = 0x001FFFFFu;

constexpr uint32_t kRycrFromShadow = 0x80000000u;

constexpr IntelRtcCounter::Traits kTraits = {
    "pxa27x", kRttrLck | 0x03FFFFFFu, kRttrLck, true, true, true,
};

std::chrono::year_month_day DateOf(uint32_t rycr) {
    using namespace std::chrono;
    return year_month_day{year{static_cast<int>((rycr >> 9) & 0xFFFu)},
                          month{(rycr >> 5) & 0xFu}, day{rycr & 0x1Fu}};
}

/* Table 21-3 (page 21-7): Day of week (DOW) valid "1 to 7", invalid "0". */
bool WristwatchDataValid(uint32_t rdcr, uint32_t rycr) {
    return DateOf(rycr).ok() && ((rdcr >> 12) & 0x1Fu) <= 23u && ((rdcr >> 6) & 0x3Fu) <= 59u &&
           (rdcr & 0x3Fu) <= 59u && ((rdcr >> 17) & 0x7u) != 0u;
}

using WristwatchAlarm = Pxa27xWristwatchAlarm;

class Pxa27xRtc : public Peripheral {
public:
    using Peripheral::Peripheral;

    bool ShouldRegister() override {
        auto* bd = emu_.TryGet<BoardContext>();
        return bd && bd->GetSocId() == SocId::Pxa270;
    }

    void OnReady() override {
        rtc_.Attach(kOscDividedHz, 1u);
        rtc_.SetExtLand([this](uint32_t rdcr, uint32_t rycr) { LandWristwatch(rdcr, rycr); });
        rtc_.SetExtTickEnabled([this] {
            const uint32_t pending = (ww_alarm_rtsr_ >> 1) & ~ww_alarm_rtsr_;
            return (pending & kWristwatchStatus) != 0u;
        });
        rtc_.ResetRttr(kRttrReset);
        ResetWristwatch();
        auto& clocks = emu_.Get<Pxa27xClockManager>();
        clocks.RegisterOscillatorListener([this] { ApplyOscillator(); });
        ApplyOscillator();
        emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind kind) {
            OnResetLine(kind);
        });
        auto& sleep = emu_.Get<GuestDeepSleep>();
        /* §21.5.2 (page 21-17): in sleep "the alarm-detect bit in the RTSR is updated if
           an RTC alarm is detected and the corresponding alarm-enable bit in the RTSR is set". */
        sleep.RegisterSleepEntryListener([this] {
            rtc_.Advance();
            match_mark_ = rtc_.MatchEvents();
            ww_mark_    = ww_matches_;
        });
        /* §21.4.6.2 (page 21-15): with PWER[WERTC] set, wake-up on "a match
           between RCNR and RTAR ... regardless of the state of the RTSR[ALE]
           bit", and on wristwatch matches regardless of RDALE1/2. */
        auto rtc_woke = [this] {
            return emu_.Get<Pxa27xPowerManager>().RtcWakeEnabled() &&
                   (rtc_.MatchEvents() != match_mark_ || ww_matches_ != ww_mark_);
        };
        sleep.RegisterParkClock([this, rtc_woke] {
            if (rtc_woke()) emu_.Get<Pxa27xPowerManager>().LatchRtcWakeEdge();
        });
        sleep.RegisterParkWakeSource(rtc_woke);
        sleep.RegisterParkWakeDue([this] {
            if (!emu_.Get<Pxa27xPowerManager>().RtcWakeEnabled()) {
                return GuestDeepSleep::kNoParkWake;
            }
            const int64_t match = rtc_.SleptNsAtEdge(rtc_.EdgesToMatch());
            const int64_t now   = WristwatchNow();
            const int64_t alarm = std::min(alarms_[0].NextMatch(calendar_, now, WristwatchAlarm::kNoMatch),
                                           alarms_[1].NextMatch(calendar_, now, WristwatchAlarm::kNoMatch));
            if (alarm == WristwatchAlarm::kNoMatch) return match;
            return std::min(match, rtc_.SleptNsAtEdge(static_cast<uint64_t>(alarm - now)));
        });
        emu_.Get<PeripheralDispatcher>().Register(this);
        rtc_.Rearm();
        emu_.Get<RtcHostSync>().RegisterTarget(
            [this](const BcdCalendar::HostDate& host, uint32_t) { TakeHostTime(host); });
    }

    uint32_t MmioBase() const override { return 0x40900000u; }
    uint32_t MmioSize() const override { return 0x00001000u; }

    uint32_t ReadWord (uint32_t addr) override;
    void     WriteWord(uint32_t addr, uint32_t value) override;

    void SaveState(StateWriter& w) override;
    void RestoreState(StateReader& r) override;
    void PostRestore() override {
        PushLevel();
        rtc_.Rearm();
    }

private:
    void ApplyOscillator() {
        if (emu_.Get<Pxa27xClockManager>().OscillatorOk()) {
            rtc_.SetOscRate(kOscCrystalHz, 1u);
        } else {
            rtc_.SetOscRate(kOscDividedHz, 1u);
        }
    }

    void PushLevel() {
        const uint32_t rtsr = rtc_.Rtsr();
        uint32_t level = 0;
        const bool wristwatch_irq = (ww_alarm_rtsr_ & (ww_alarm_rtsr_ >> 1) & kWristwatchStatus) != 0u;
        if (wristwatch_irq || ((rtsr & IntelRtcCounter::kRtsrAl) && (rtsr & IntelRtcCounter::kRtsrAle)))
            level |= kIntcAlarmBit;
        if ((rtsr & IntelRtcCounter::kRtsrHz) && (rtsr & IntelRtcCounter::kRtsrHze))
            level |= kIntcHzBit;
        static_cast<Pxa2xxIntc&>(emu_.Get<IrqController>())
            .SetSourceLevel(kIntcAlarmBit | kIntcHzBit, level);
    }

    void OnStatus() {
        CountWristwatchMatches();
        PushLevel();
    }

    /* Figure 21-1 (page 21-3): the trimmer's 1-Hz clock feeds both the timer
       and the wristwatch. */
    int64_t WristwatchNow() const {
        return ww_base_ + static_cast<int64_t>(rtc_.HzEdges() - ww_mark_edges_);
    }

    void CountWristwatchMatches() {
        const int64_t now = WristwatchNow();
        for (size_t i = 0; i < alarms_.size(); ++i) {
            if (alarms_[i].NextMatch(calendar_, ww_eval_, now) == WristwatchAlarm::kNoMatch) continue;
            ++ww_matches_;
            const uint32_t status = kWristwatchStatusBits[i];
            if ((ww_alarm_rtsr_ & (status << 1)) != 0u) ww_alarm_rtsr_ |= status;
        }
        ww_eval_ = now;
    }

    void SetWristwatch(int64_t secs) {
        ww_base_       = secs;
        ww_mark_edges_ = rtc_.HzEdges();
        ww_eval_       = secs;
    }

    /* Table 21-14 (page 21-24) Reset: WOM 1, DOW 7, 00:00:00; Table 21-15
       (page 21-25) Reset: YEAR 2000, MONTH 1, DOM 1. */
    void ResetWristwatch() {
        rtc_.Advance();
        SetWristwatch(BcdCalendar::EpochSeconds(2000u, 1u, 1u, 0u, 0u, 0u));
        SetDayFields(7u, 1u, 1u);
        rycr_shadow_  = 0u;
        rycr_pending_ = false;
        alarms_ = {};
        ww_alarm_rtsr_ = 0;
    }

    /* §21.4.2 (page 21-6): "The counters subsection counts the current time and year";
       §21.4.2.3.2 (page 21-8): "Any attempt to write invalid or incorrect data to the
       counter registers results in unpredictable behavior." */
    void SetDayFields(uint32_t dow, uint32_t wom, uint32_t dom) {
        calendar_.day_of_week = dow;
        calendar_.anchor_day = Pxa27xWristwatchCalendar::EpochDay(ww_base_);
        calendar_.held_week = wom;
        calendar_.week_tracks_date = wom == Pxa27xWristwatchCalendar::WeekOfMonthForDay(dom);
    }

    void OnResetLine(ResetLineKind kind) {
        if (emu_.Get<GuestCpuReset>().DeliveredResetWasResume()) return;
        if (kind == ResetLineKind::Other) return;
        rtc_.ResetCounter();
        if (kind == ResetLineKind::Rtc) rtc_.ResetRttr(kRttrReset);
        ResetWristwatch();
        rtc_.Rearm();
        PushLevel();
    }

    uint32_t ReadRdcr() const;
    uint32_t ReadRycr() const;
    void     WriteRdcr(uint32_t rdcr);
    void     LandWristwatch(uint32_t rdcr, uint32_t rycr);
    void     TakeHostTime(const BcdCalendar::HostDate& host);
    void     WriteRtsr(uint32_t value);
    void     WriteAlarmDay(WristwatchAlarm& alarm, uint32_t value);
    void     WriteAlarmYear(WristwatchAlarm& alarm, uint32_t value);

    IntelRtcCounter rtc_{emu_, kTraits, [this] { OnStatus(); }};
    uint64_t        match_mark_ = 0;
    int64_t         ww_base_       = 0;
    uint64_t        ww_mark_edges_ = 0;
    int64_t         ww_eval_       = 0;
    uint64_t        ww_matches_    = 0;
    uint64_t        ww_mark_       = 0;
    std::array<WristwatchAlarm, 2> alarms_{};
    uint32_t        ww_alarm_rtsr_ = 0;
    uint32_t        rycr_shadow_   = 0;
    bool            rycr_pending_  = false;
    Pxa27xWristwatchCalendar calendar_{};
};

uint32_t Pxa27xRtc::ReadRdcr() const {
    using namespace std::chrono;
    const sys_seconds now{seconds{WristwatchNow()}};
    const auto days = floor<std::chrono::days>(now);
    const hh_mm_ss hms{now - days};
    /* Table 21-14 (page 21-24): "19:17 R/W DOW Day of Week-1 (Sunday) through 7
       (Saturday)", "22:20 R/W WOM Week of Month-1 (first week) through 5". */
    const uint32_t dow = calendar_.DayOfWeek(days.time_since_epoch().count());
    const uint32_t dom = unsigned{year_month_day{days}.day()};
    const uint32_t wom = calendar_.WeekOfMonth(dom);
    return (wom << 20) | (dow << 17) |
           (static_cast<uint32_t>(hms.hours().count())   << 12) |
           (static_cast<uint32_t>(hms.minutes().count()) <<  6) |
            static_cast<uint32_t>(hms.seconds().count());
}

uint32_t Pxa27xRtc::ReadRycr() const {
    using namespace std::chrono;
    const year_month_day ymd{floor<days>(sys_seconds{seconds{WristwatchNow()}})};
    return (static_cast<uint32_t>(int{ymd.year()}) << 9) |
           (static_cast<uint32_t>(unsigned{ymd.month()}) << 5) |
            static_cast<uint32_t>(unsigned{ymd.day()});
}

void Pxa27xRtc::WriteRdcr(uint32_t rdcr) {
    rtc_.Advance();
    const uint32_t rycr = rycr_pending_ ? rycr_shadow_ : ReadRycr();
    if (!WristwatchDataValid(rdcr, rycr)) {
        emu_.Get<Fatal>().Die("Pxa27xRtc: wristwatch write with invalid data RDCR 0x%08X RYCR 0x%08X",
                              rdcr, rycr);
    }
    const uint32_t shadow = rycr_pending_ ? (kRycrFromShadow | rycr_shadow_) : 0u;
    rycr_pending_ = false;
    rtc_.WriteExt(rdcr, shadow);
    emu_.Get<RtcHostSync>().GuestSetTime();
}

/* §21.4.2.3.1 (page 21-8): "Write the RDCR with new data-the RYCR (with current data) and
   the RDCR (with new data) is written." */
void Pxa27xRtc::LandWristwatch(uint32_t rdcr, uint32_t shadow) {
    using namespace std::chrono;
    const uint32_t       rycr = (shadow & kRycrFromShadow) != 0u ? (shadow & kRycrMask) : ReadRycr();
    const year_month_day ymd  = DateOf(rycr);
    CountWristwatchMatches();
    SetWristwatch(BcdCalendar::EpochSeconds(static_cast<uint32_t>(int{ymd.year()}), unsigned{ymd.month()},
                                            unsigned{ymd.day()}, (rdcr >> 12) & 0x1Fu, (rdcr >> 6) & 0x3Fu,
                                            rdcr & 0x3Fu));
    SetDayFields((rdcr >> 17) & 0x7u, (rdcr >> 20) & 0x7u, unsigned{ymd.day()});
}

void Pxa27xRtc::TakeHostTime(const BcdCalendar::HostDate& host) {
    rtc_.Advance();
    CountWristwatchMatches();
    SetWristwatch(BcdCalendar::EpochSeconds(host.year, host.month, host.date, host.hour, host.min, host.sec));
    SetDayFields(host.wday + 1u, Pxa27xWristwatchCalendar::WeekOfMonthForDay(host.date), host.date);
    rtc_.Rearm();
}

/* Table 21-7: AL / HZ clear by writing ones, ALE / HZE are read/write. */
void Pxa27xRtc::WriteRtsr(uint32_t value) {
    if ((value & kRtsrUnsupportedEnables) != 0u) {
        emu_.Get<Fatal>().Die("Pxa27xRtc: RTSR write 0x%08X enables a stopwatch or periodic alarm", value);
    }
    rtc_.Advance();
    ww_alarm_rtsr_ = ((ww_alarm_rtsr_ & ~value) & kWristwatchStatus) | (value & kWristwatchEnable);
    rtc_.WriteRtsr(value & kRtsrLow);
}

void Pxa27xRtc::WriteAlarmDay(WristwatchAlarm& alarm, uint32_t value) {
    rtc_.Advance();
    alarm.day = value & kRdcrMask;
    if (alarm.year_pending != 0u) alarm.year = alarm.year_shadow;
    alarm.year_pending = 0u;
    rtc_.Rearm();
}

void Pxa27xRtc::WriteAlarmYear(WristwatchAlarm& alarm, uint32_t value) {
    alarm.year_shadow = value & kRycrMask;
    alarm.year_pending = 1u;
}

uint32_t Pxa27xRtc::ReadWord(uint32_t addr) {
    rtc_.Rearm();
    switch (addr - MmioBase()) {
        case 0x00: return rtc_.Rcnr();
        case 0x04: return rtc_.Rtar();
        case 0x08: return rtc_.Rtsr() | ww_alarm_rtsr_;
        case 0x0C: return rtc_.Rttr();
        case 0x10: return ReadRdcr() & kRdcrMask;
        case 0x14: return ReadRycr() & kRycrMask;
        case 0x18: return alarms_[0].day;
        case 0x1C: return alarms_[0].year;
        case 0x20: return alarms_[1].day;
        case 0x24: return alarms_[1].year;
    }
    HaltUnsupportedAccess("ReadWord", addr, 0);
}

void Pxa27xRtc::WriteWord(uint32_t addr, uint32_t value) {
    switch (addr - MmioBase()) {
        case 0x00: rtc_.WriteRcnr(value); return;
        case 0x04: rtc_.WriteRtar(value); return;
        case 0x08: WriteRtsr(value);      return;
        case 0x0C: rtc_.WriteRttr(value);         return;
        case 0x10: WriteRdcr(value & kRdcrMask); return;
        /* §21.4.2.3.1 (page 21-8): "When the write for RYCR is executed, the
           new data for RYCR is first written into an internal register." */
        case 0x14:
            rycr_shadow_  = value & kRycrMask;
            rycr_pending_ = true;
            return;
        case 0x18: WriteAlarmDay(alarms_[0], value);  return;
        case 0x1C: WriteAlarmYear(alarms_[0], value); return;
        case 0x20: WriteAlarmDay(alarms_[1], value);  return;
        case 0x24: WriteAlarmYear(alarms_[1], value); return;
    }
    HaltUnsupportedAccess("WriteWord", addr, value);
}

void Pxa27xRtc::SaveState(StateWriter& w) {
    rtc_.Save(w);
    w.Write("ww_live", WristwatchNow());
    w.Write("rycr_shadow", rycr_shadow_);
    w.Write<uint8_t>("rycr_pending", rycr_pending_ ? 1u : 0u);
    w.Write("ww_dow", (ReadRdcr() >> 17) & 0x7u);
    w.Write("ww_wom_held", calendar_.held_week);
    w.Write<uint8_t>("ww_wom_tracks", calendar_.week_tracks_date ? 1u : 0u);
    w.Write("ww_alarm_rtsr", ww_alarm_rtsr_);
    for (uint32_t i = 0; i < alarms_.size(); ++i) {
        const auto& alarm = alarms_[i];
        w.BeginFrame(i);
        w.Write("rdar", alarm.day);
        w.Write("ryar", alarm.year);
        w.Write("ryar_shadow", alarm.year_shadow);
        w.Write("ryar_pending", alarm.year_pending);
        w.EndFrame();
    }
}

void Pxa27xRtc::RestoreState(StateReader& r) {
    rtc_.Restore(r);
    int64_t  ww_live = 0;
    uint8_t  pending = 0, tracks = 0;
    uint32_t dow = 0;
    r.Read("ww_live", ww_live);
    r.Read("rycr_shadow", rycr_shadow_);
    r.Read("rycr_pending", pending);
    r.Read("ww_dow", dow);
    r.Read("ww_wom_held", calendar_.held_week);
    r.Read("ww_wom_tracks", tracks);
    if (pending > 1u || tracks > 1u || dow == 0u || dow > 7u || calendar_.held_week > 7u) {
        r.Reject("Pxa27xRtc: restored RYCR pending %u, DOW %u, WOM %u or WOM tracking %u out of "
                 "range", pending, dow, calendar_.held_week, tracks);
    }
    rycr_pending_ = pending != 0u;
    calendar_.week_tracks_date = tracks != 0u;
    SetWristwatch(ww_live);
    calendar_.day_of_week = dow;
    calendar_.anchor_day = Pxa27xWristwatchCalendar::EpochDay(ww_live);
    alarms_ = {};
    ww_alarm_rtsr_ = 0u;
    if (r.Remaining() == 0u) return;

    r.Read("ww_alarm_rtsr", ww_alarm_rtsr_);
    if ((ww_alarm_rtsr_ & ~(kWristwatchStatus | kWristwatchEnable)) != 0u)
        r.Reject("invalid PXA27x wristwatch alarm status");
    for (uint32_t i = 0; i < alarms_.size(); ++i) {
        if (r.EnterFrame() != i) r.Reject("invalid PXA27x wristwatch alarm index");
        auto& alarm = alarms_[i];
        r.Read("rdar", alarm.day);
        r.Read("ryar", alarm.year);
        r.Read("ryar_shadow", alarm.year_shadow);
        r.Read("ryar_pending", alarm.year_pending);
        r.LeaveFrame();
        if ((alarm.day & ~kRdcrMask) != 0u
            || ((alarm.year | alarm.year_shadow) & ~kRycrMask) != 0u
            || alarm.year_pending > 1u) {
            r.Reject("invalid PXA27x wristwatch alarm register values");
        }
    }
}

}  // namespace

REGISTER_SERVICE(Pxa27xRtc);

}
