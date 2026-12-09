#include "casio_companion_touch.h"

#include "../../socs/vr41xx/vr41xx_piu_regs.h"
#include "../../socs/vr41xx/vr41xx_piu_state_table.h"
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/log.h>
#include <cerfcore/state/state_stream.h>

#include <cstdio>

namespace cerfcore {

namespace {

using cerf_vr41xx_piu_detail::CntReadValue;
using cerf_vr41xx_piu_detail::CntWriteProhibited;
using cerf_vr41xx_piu_detail::EnterStandby;
using cerf_vr41xx_piu_detail::IntervalScanStopped;
using cerf_vr41xx_piu_detail::PenChangeDetected;
using cerf_vr41xx_piu_detail::StateAfterCntWrite;
using cerf_vr41xx_piu_detail::StopAfterScan;
using cerf_vr41xx_piu_detail::Vr41xxPiuPageStatus;
using cerf_vr41xx_piu_detail::Vr41xxPiuPower;
using cerf_vr41xx_piu_detail::kPadAdpIntr;
using cerf_vr41xx_piu_detail::kPadCmdIntr;
using cerf_vr41xx_piu_detail::kPage0Intr;
using cerf_vr41xx_piu_detail::kPage1Intr;
using cerf_vr41xx_piu_detail::kPenChgIntr;
using cerf_vr41xx_piu_detail::kAtStart;
using cerf_vr41xx_piu_detail::kAtStop;
using cerf_vr41xx_piu_detail::kCntStored;
using cerf_vr41xx_piu_detail::kPadRst;
using cerf_vr41xx_piu_detail::kStCmdScan;
using cerf_vr41xx_piu_detail::kStDisable;
using cerf_vr41xx_piu_detail::kStIntervalNext;
using cerf_vr41xx_piu_detail::kStPenDataScan;
using cerf_vr41xx_piu_detail::kStStandby;
using cerf_vr41xx_piu_detail::kStWaitPenTouch;

constexpr uint32_t kOffCtrl300  = 0x0300u;
constexpr uint32_t kOffParam308 = 0x0308u;
constexpr uint32_t kOffParam30C = 0x030Cu;
constexpr uint32_t kOffParam310 = 0x0310u;
constexpr uint32_t kOffCommand314 = 0x0314u;
constexpr uint32_t kOffParam318 = 0x0318u;
constexpr uint32_t kOffCfg3C8   = 0x03C8u;
constexpr uint32_t kOffAdc0 = 0x0320u;
constexpr uint32_t kOffAdc1 = 0x0350u;
constexpr uint32_t kOffCommandData390 = 0x0390u;

constexpr uint32_t kScanIntervalMask = 0x07FFu;

constexpr uint16_t kPageValid         = 0x8000u;
constexpr uint32_t kPageBufferStored  = 0x8FFFu;

constexpr uint32_t kOffIntCause0304 = 0x0304u;
constexpr uint32_t kIntEnableMask   = 0x7F00u;
constexpr uint32_t kIntStatusMask   = 0x00FFu;

constexpr uint16_t kAdcMax = 0x0FFFu;
constexpr uint16_t kReleasedPanelSample = cerf_vr41xx_piu_detail::kUndrivenPortSample;

uint16_t ToAdc(int surface_coord) {
    int v = surface_coord;
    if (v < 0) v = 0;
    if (v > static_cast<int>(kAdcMax)) v = static_cast<int>(kAdcMax);
    return static_cast<uint16_t>(v);
}

}

void CasioCompanionTouch::Init(CerfEmulator& emu, std::function<void()> on_status_change, HaltFn halt,
                               PanelFn panel, PortFn port) {
    emu_              = &emu;
    on_status_change_ = std::move(on_status_change);
    halt_             = std::move(halt);
    panel_            = std::move(panel);
    port_             = std::move(port);
    samples_.Init(emu, [this] { OnSampleEvent(); }, halt_);
    emu.Get<GuestCycleClock>().RegisterRateListener([this] { OnRateChange(); });
    pens_.Attach(emu, [this](const HostPenInput::Pen& pen) {
        std::lock_guard<std::mutex> lk(mtx_);
        ApplyPenLocked(pen.kind == HostPenInput::kPenDown || pen.kind == HostPenInput::kZoneDown, pen.x, pen.y);
    });
}

void CasioCompanionTouch::PressPanelZone(uint16_t panel_x, uint16_t panel_y) {
    pens_.Queue(HostPenInput::ZoneEdge(true, panel_x, panel_y));
}

void CasioCompanionTouch::ReleasePanelZone() { pens_.Queue(HostPenInput::ZoneEdge(false, 0, 0)); }

bool CasioCompanionTouch::TryReadWord(uint32_t off, uint32_t& out) {
    std::lock_guard<std::mutex> lk(mtx_);
    if (off >= kOffAdc0 && off < kOffAdc0 + 16u && (off & 3u) == 0u) {
        out = adc0_[(off - kOffAdc0) / 4u];
        return true;
    }
    if (off >= kOffAdc1 && off < kOffAdc1 + 16u && (off & 3u) == 0u) {
        out = adc1_[(off - kOffAdc1) / 4u];
        return true;
    }
    switch (off) {
        case kOffCtrl300:
            out = CntReadValue(false, contact_.Stc(), state_, ctrl_300_);
            return true;
        case kOffCommand314:
            out = command_314_;
            return true;
        case kOffParam318:
            out = param_318_;
            return true;
        case kOffCommandData390:
            out = command_data_390_;
            return true;
        case kOffCfg3C8:
            out = cfg_3C8_;
            return true;
        case kOffIntCause0304:
            out = int_enable_.load(std::memory_order_acquire) | pages_.OlderPageOvp(next_page_) | Status();
            return true;
        default:                 return false;
    }
}

bool CasioCompanionTouch::TryWriteWord(uint32_t off, uint32_t value) {
    std::lock_guard<std::mutex> lk(mtx_);
    if (off >= kOffAdc0 && off < kOffAdc0 + 16u && (off & 3u) == 0u) {
        adc0_[(off - kOffAdc0) / 4u] = static_cast<uint16_t>(value & kPageBufferStored);
        return true;
    }
    if (off >= kOffAdc1 && off < kOffAdc1 + 16u && (off & 3u) == 0u) {
        adc1_[(off - kOffAdc1) / 4u] = static_cast<uint16_t>(value & kPageBufferStored);
        return true;
    }
    switch (off) {
        case kOffCtrl300:
            WriteControlLocked(value);
            return true;
        case kOffCommand314:
            command_314_ = value;
            return true;
        case kOffParam308:
            if ((value & ~kScanIntervalMask) != 0u) HaltRegisterValue("+0x308 SCANINTVAL write 0x%X sets RFU bits", value);
            param_308_ = value;
            if (samples_.Running()) samples_.Rescale(SampleIntervalLocked());
            else if (SamplingLocked()) samples_.Start(SampleIntervalLocked());
            return true;
        case kOffParam30C:
            param_30C_ = value;
            return true;
        case kOffParam310:
            param_310_ = value;
            return true;
        case kOffParam318:
            param_318_ = value;
            return true;
        case kOffCfg3C8:
            cfg_3C8_ = value;
            return true;
        case kOffIntCause0304:
            int_enable_.store(value & kIntEnableMask, std::memory_order_release);
            ClearStatus(value & kIntStatusMask);
            NotifyStatus();
            return true;
        default: return false;
    }
}

uint32_t CasioCompanionTouch::Status() const {
    return pages_.Bits() |
           (pen_event_.load(std::memory_order_acquire) ? uint32_t{kPenChgIntr} : 0u) |
           (command_pending_.load(std::memory_order_acquire) ? uint32_t{kPadCmdIntr} : 0u);
}

void CasioCompanionTouch::ClearStatus(uint32_t bits) {
    InvalidatePagesLocked(pages_.Ack(static_cast<uint16_t>(bits)));
    if (bits & kPenChgIntr) {
        pen_event_.store(false, std::memory_order_release);
        contact_.PenChgCleared();
    }
    if (bits & kPadCmdIntr) command_pending_.store(false, std::memory_order_release);
    if (bits & kPadAdpIntr) command_data_390_ = static_cast<uint16_t>(command_data_390_ & ~kPageValid);
}

void CasioCompanionTouch::InvalidatePagesLocked(uint16_t pages) {
    if (pages & kPage0Intr) {
        for (uint16_t& v : adc0_) v = static_cast<uint16_t>(v & ~kPageValid);
    }
    if (pages & kPage1Intr) {
        for (uint16_t& v : adc1_) v = static_cast<uint16_t>(v & ~kPageValid);
    }
}

void CasioCompanionTouch::DataLostLocked(uint16_t lost_page) {
    pages_.Lose(lost_page);
    EnterStandby(state_, ctrl_300_);
    LOG(Periph, "[COMPANION] touch data lost, %s\n",
        lost_page == Vr41xxPiuPageStatus::kNoPage ? "both pages hold valid data" : "set not done within its interval");
    NotifyStatus();
}

void CasioCompanionTouch::WriteControlLocked(uint32_t value) {
    if ((value & kPadRst) != 0u) {
        ResetPiuLocked();
        return;
    }
    const uint16_t old = ctrl_300_;
    const uint16_t cfg = static_cast<uint16_t>(value & kCntStored);
    if (CntWriteProhibited(state_, old, cfg)) HaltProhibitedWrite(old, cfg);
    const uint16_t next = StateAfterCntWrite(state_, old, cfg, 0u, Vr41xxPiuPower::kUngated);
    ctrl_300_ = cfg;
    const bool scan_stopped = IntervalScanStopped(state_, old, cfg);
    const bool forced       = state_ == kStStandby && next == kStPenDataScan;
    const bool entered_wait = state_ != kStWaitPenTouch && next == kStWaitPenTouch;
    const bool entered_cmd  = state_ != kStCmdScan && next == kStCmdScan;
    state_ = next;
    if (scan_stopped) EnterStandby(state_, ctrl_300_);
    if (forced) {
        StartPenScanLocked();
        return;
    }
    if (entered_cmd) CommandScanLocked();
    if (state_ == kStCmdScan) StopAfterScan(state_, ctrl_300_);
    if (entered_wait && PenChangeDetected(state_, pen_down_)) {
        pen_event_.store(true, std::memory_order_release);
        NotifyStatus();
    }
    StartTouchScanLocked();
}

void CasioCompanionTouch::HaltProhibitedWrite(uint16_t old_cfg, uint16_t new_cfg) const {
    char reason[96];
    std::snprintf(reason, sizeof(reason), "PIUCNTREG 0x%04X -> 0x%04X prohibited in PADSTATE %u",
                  static_cast<unsigned>(old_cfg), static_cast<unsigned>(new_cfg), static_cast<unsigned>(state_));
    halt_(reason);
}

void CasioCompanionTouch::ResetPiuLocked() {
    ctrl_300_ = 0u;
    state_    = kStDisable;
    for (uint16_t& v : adc0_) v = 0u;
    for (uint16_t& v : adc1_) v = 0u;
    next_page_        = 0u;
    command_data_390_ = 0u;
    pages_.Reset();
    pen_event_.store(false, std::memory_order_release);
    command_pending_.store(false, std::memory_order_release);
    contact_.PenChgCleared();
    NotifyStatus();
}

bool CasioCompanionTouch::StartTouchScanLocked() {
    if (!pen_down_ || state_ != kStWaitPenTouch || (ctrl_300_ & kAtStart) == 0u) return false;
    StartPenScanLocked();
    return true;
}

void CasioCompanionTouch::StartPenScanLocked() {
    state_ = kStPenDataScan;
    samples_.Start(SampleIntervalLocked());
    NotifyStatus();
}

void CasioCompanionTouch::CommandScanLocked() {
    command_data_390_ = static_cast<uint16_t>((port_(command_314_) & kAdcMax) | kPageValid);
    LOG(Periph, "[COMPANION] A/D command scan 0x%X -> 0x%03X\n", command_314_, command_data_390_ & kAdcMax);
    command_pending_.store(true, std::memory_order_release);
    NotifyStatus();
}

bool CasioCompanionTouch::IrqPending() const {
    return (Status() & (int_enable_.load(std::memory_order_acquire) >> 8) & kIntStatusMask) != 0u;
}

void CasioCompanionTouch::NotifyStatus() {
    on_status_change_();
}

bool CasioCompanionTouch::TryReadHalf(uint32_t off, uint16_t& out) {
    uint32_t word = 0;
    if ((off & 3u) != 0u || !TryReadWord(off, word)) return false;
    out = static_cast<uint16_t>(word);
    return true;
}

bool CasioCompanionTouch::TryWriteHalf(uint32_t off, uint16_t value) {
    return (off & 3u) == 0u && TryWriteWord(off, value);
}

void CasioCompanionTouch::SetPen(bool down, int surface_x, int surface_y) {
    pens_.Track(surface_x, surface_y);
    pens_.QueueEdge(down, surface_x, surface_y);
}

void CasioCompanionTouch::OnCaptureLost() {
    const HostPenInput::Point p = pens_.Latest();
    SetPen(false, p.x, p.y);
}

bool CasioCompanionTouch::SamplingLocked() const {
    return state_ == kStPenDataScan || state_ == kStIntervalNext;
}

void CasioCompanionTouch::PresentSampleLocked() {
    if (pages_.Full()) {
        DataLostLocked(Vr41xxPiuPageStatus::kNoPage);
        return;
    }
    const uint16_t x  = pen_down_ ? raw_x_ : kReleasedPanelSample;
    const uint16_t xm = pen_down_ ? static_cast<uint16_t>(kAdcMax - raw_x_) : kReleasedPanelSample;
    const uint16_t y  = pen_down_ ? raw_y_ : kReleasedPanelSample;
    const uint16_t ym = pen_down_ ? static_cast<uint16_t>(kAdcMax - raw_y_) : kReleasedPanelSample;
    uint16_t (&page)[4] = next_page_ == 0u ? adc0_ : adc1_;
    page[0] = static_cast<uint16_t>(x | kPageValid);
    page[1] = static_cast<uint16_t>(xm | kPageValid);
    page[2] = static_cast<uint16_t>(y | kPageValid);
    page[3] = static_cast<uint16_t>(ym | kPageValid);
    pages_.Present(next_page_);
    next_page_ ^= 1u;
    state_ = kStIntervalNext;
    if (!StopAfterScan(state_, ctrl_300_) && PenChangeDetected(state_, pen_down_)) {
        pen_event_.store(true, std::memory_order_release);
        if ((ctrl_300_ & kAtStop) != 0u) state_ = kStWaitPenTouch;
    }
    NotifyStatus();
}

void CasioCompanionTouch::ApplyPenLocked(bool down, int surface_x, int surface_y) {
    const PanelPoint adc = panel_(surface_x, surface_y);
    raw_x_ = ToAdc(adc.x);
    raw_y_ = ToAdc(adc.y);
    if (down == pen_down_) return;
    contact_.Edge(down, pen_event_.load(std::memory_order_acquire));
    if (PenChangeDetected(state_, down)) pen_event_.store(true, std::memory_order_release);
    pen_down_ = down;
    if (StartTouchScanLocked()) return;
    if (!down && state_ == kStIntervalNext && (ctrl_300_ & kAtStop) != 0u) state_ = kStWaitPenTouch;
    NotifyStatus();
}

uint32_t CasioCompanionTouch::SampleIntervalLocked() const {
    return param_308_ & kScanIntervalMask;
}

void CasioCompanionTouch::HaltRegisterValue(const char* format, uint32_t value) const {
    char reason[128];
    std::snprintf(reason, sizeof(reason), format, static_cast<unsigned>(value));
    halt_(reason);
}

void CasioCompanionTouch::PowerOnRegisters() {
    std::lock_guard<std::mutex> lk(mtx_);
    ctrl_300_   = 0;
    state_      = kStDisable;
    param_308_  = 0;
    param_30C_  = 0;
    param_310_  = 0;
    command_314_ = 0;
    param_318_  = 0;
    cfg_3C8_    = 0;
    command_data_390_ = 0;
    for (uint16_t& v : adc0_) v = 0;
    for (uint16_t& v : adc1_) v = 0;
    next_page_ = 0;
    samples_.Stop();
    contact_.Reset();
    pages_.Reset();
    pen_event_.store(false, std::memory_order_release);
    command_pending_.store(false, std::memory_order_release);
    int_enable_.store(0u, std::memory_order_release);
}

void CasioCompanionTouch::OnSampleEvent() {
    std::lock_guard<std::mutex> lk(mtx_);
    if (!samples_.Running()) return;
    if (SamplingLocked()) {
        if (samples_.Overruns()) DataLostLocked(next_page_);
        else PresentSampleLocked();
    }
    if (!SamplingLocked()) {
        samples_.Stop();
        return;
    }
    samples_.ArmNext();
}

void CasioCompanionTouch::OnRateChange() {
    std::lock_guard<std::mutex> lk(mtx_);
    if (samples_.Running()) samples_.Rescale(SampleIntervalLocked());
}

void CasioCompanionTouch::SaveState(StateWriter& w) const {
    std::lock_guard<std::mutex> lk(mtx_);
    w.Write("ctrl_300", ctrl_300_);
    w.Write("param_308", param_308_);
    w.Write("param_30C", param_30C_);
    w.Write("param_310", param_310_);
    w.Write("param_318", param_318_);
    w.Write("command_314", command_314_);
    w.Write("cfg_3C8", cfg_3C8_);
    for (uint16_t v : adc0_) w.Write("adc0", v);
    for (uint16_t v : adc1_) w.Write("adc1", v);
    w.Write("command_data_390", command_data_390_);
    w.Write<uint8_t>("command_pending", command_pending_.load(std::memory_order_acquire) ? 1u : 0u);
    w.Write("int_enable_0304", int_enable_.load(std::memory_order_acquire));
    w.Write<uint8_t>("pen_down", pen_down_ ? 1u : 0u);
    w.Write<uint8_t>("pen_change_pending", pen_event_.load(std::memory_order_acquire) ? 1u : 0u);
    pages_.Save(w);
    w.Write("next_page", next_page_);
    w.Write("padstate", state_);
    contact_.Save(w);
    samples_.Save(w);
}

void CasioCompanionTouch::RestoreState(StateReader& r) {
    std::lock_guard<std::mutex> lk(mtx_);
    r.Read("ctrl_300", ctrl_300_);
    r.Read("param_308", param_308_);
    r.Read("param_30C", param_30C_);
    r.Read("param_310", param_310_);
    r.Read("param_318", param_318_);
    r.Read("command_314", command_314_);
    r.Read("cfg_3C8", cfg_3C8_);
    for (uint16_t& v : adc0_) r.Read("adc0", v);
    for (uint16_t& v : adc1_) r.Read("adc1", v);
    r.Read("command_data_390", command_data_390_);
    uint8_t command_pending = 0;
    r.Read("command_pending", command_pending);
    command_pending_.store(command_pending != 0u, std::memory_order_release);
    uint32_t int_enable = 0;
    r.Read("int_enable_0304", int_enable);
    int_enable_.store(int_enable, std::memory_order_release);
    uint8_t pen_down   = 0;
    uint8_t pen_change = 0;
    r.Read("pen_down", pen_down);
    r.Read("pen_change_pending", pen_change);
    pages_.Restore(r);
    r.Read("next_page", next_page_);
    r.Read("padstate", state_);
    pen_event_.store(pen_change != 0u, std::memory_order_release);
    contact_.Restore(r, pen_change != 0u);
    samples_.Restore(r, param_308_ & kScanIntervalMask);
    pen_down_ = false;
    pens_.Clear();
    if (pen_down == 0u) return;
    contact_.Edge(false, pen_event_.load(std::memory_order_acquire));
    if (PenChangeDetected(state_, false)) pen_event_.store(true, std::memory_order_release);
    if (state_ == kStIntervalNext && (ctrl_300_ & kAtStop) != 0u) state_ = kStWaitPenTouch;
}

void CasioCompanionTouch::PostRestore() {
    std::lock_guard<std::mutex> lk(mtx_);
    samples_.ArmRestored();
}

}
