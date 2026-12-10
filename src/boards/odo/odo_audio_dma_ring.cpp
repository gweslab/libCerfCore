#define NOMINMAX

#include "odo_audio_dma_ring.h"
#include "odo_touch_sound.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/core/log.h>
#include "../../peripherals/philips_ucb1200/ucb1x00_codec.h"
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/hibernation.h>
#include <cerfcore/state/state_stream.h>

namespace cerfcore {

RasterFrame OdoAudioDmaRing::RingFrame() {
    RasterFrame frame;
    frame.ticks   = kPageSamples * kPages;
    frame.edge[0] = kPageSamples;
    frame.edge[1] = kPageSamples * kPages;
    frame.edges   = kPages;
    return frame;
}

void OdoAudioDmaRing::OnReady() {
    OdoDmaPointerPair::OnReady();
    clock_ = &emu_.Get<GuestCycleClock>();
    event_ = clock_->Add([this] { CatchUp(); });
    clock_->RegisterRateListener([this] { OnRateChange(); });
    emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind) { ResetLine(); });
    emu_.Get<Ucb1x00Codec>().RegisterBeforeChange([this] {
        if (!emu_.Get<GuestCpuReset>().Delivering()) Settle();
    });
    emu_.Get<Hibernation>().RegisterPreSaveListener([this] { Settle(); });
}

void OdoAudioDmaRing::ResetLine() {
    running_ = false;
    clock_->Disarm(event_);
    offset_ = 0;
    done_   = 0;
    OnStreamDrop();
}

void OdoAudioDmaRing::CatchUp() {
    while (running_ && clock_->Cycles() >= NextEdgeCycle()) OnPageEnd();
}

void OdoAudioDmaRing::WriteHalf(uint32_t addr, uint16_t value) {
    const uint32_t off = addr - MmioBase();
    if (!IsSlot(off)) HaltUnsupportedAccess("WriteHalf", addr, value);
#if CERF_DEV_MODE
    LOG(Periph, "Odo %s write +0x%02X = 0x%04X\n", PortName(), off, value);
#endif
    Settle();
    Store(off, value);
    if (off == kSlotDmaLow) {
        offset_ = 0;
        if (running_) StartRing(0u);
        return;
    }
    if (running_) OnPageStart(PageAddress(), done_);
}

uint16_t OdoAudioDmaRing::ReadHalf(uint32_t addr) {
    const uint32_t off = addr - MmioBase();
    if (!IsSlot(off)) HaltUnsupportedAccess("ReadHalf", addr, 0);
    if (off != kSlotDmaLow) {
        emu_.Get<Fatal>().Die("odo audio: %s read of the pointer high half at +0x%02X; what its "
                              "upper bits return is not modelled", PortName(), off);
    }
    Settle();
    const uint16_t value = LiveAddressLow();
#if CERF_DEV_MODE
    LOG(Periph, "Odo %s read  +0x%02X -> 0x%04X\n", PortName(), off, value);
#endif
    return value;
}

void OdoAudioDmaRing::SetEnabled(bool enabled) {
    if (enabled == running_) return;
    if (enabled) {
        running_ = true;
        OnStreamStart();
        StartRing(offset_);
        return;
    }
    Settle();
    offset_  = Offset();
    running_ = false;
    clock_->Disarm(event_);
    OnStreamStop();
}

bool OdoAudioDmaRing::PlaceGrid(uint32_t offset, uint64_t phase, uint64_t phase_den) {
    if (!scan_.Resume(clock_->Cycles(), clock_->ClockRate(), kSampleClock, RingFrame(),
                      TickPosition{offset, phase, phase_den})) {
        return false;
    }
    page_            = offset / kPageSamples;
    page_start_tick_ = offset - offset % kPageSamples;
    done_            = offset % kPageSamples;
    return true;
}

void OdoAudioDmaRing::RequireScan(bool placed, const char* what) {
    if (placed) return;
    const GuestCycleClock::Rate core = clock_->ClockRate();
    emu_.Get<Fatal>().Die(
        "odo audio: %s %s does not fit the 64-bit scale of the %u Hz sample clock "
        "against the %llu/%llu Hz core", PortName(), what, kSampleRateHz,
        static_cast<unsigned long long>(core.num),
        static_cast<unsigned long long>(core.den));
}

void OdoAudioDmaRing::StartRing(uint32_t offset) {
    RequireScan(PlaceGrid(offset, 0u, 1u), "sample grid");
    OnPageStart(PageAddress(), done_);
    ArmPageEnd();
}

uint64_t OdoAudioDmaRing::NextEdgeCycle() {
    uint64_t at = 0;
    RequireScan(scan_.EdgeCycle(page_start_tick_ / kPageSamples, at), "next page end");
    return at;
}

void OdoAudioDmaRing::ArmPageEnd() { clock_->Arm(event_, NextEdgeCycle()); }

void OdoAudioDmaRing::OnPageEnd() {
    if (done_ < kPageSamples) OnTransfer(PageAddress(), done_, kPageSamples);
    auto& status = emu_.Get<OdoTouchSound>();
    if (status.RaiseSoundStrBits(DoneBit())) {
        LOG(Periph, "Odo %s: page %u ended while the previous page-done was still set\n",
            PortName(), page_);
        status.RaiseSoundStrBits(OverrunBit());
    }
    page_             = (page_ + 1u) % kPages;
    page_start_tick_ += kPageSamples;
    done_             = 0;
    OnPageStart(PageAddress(), 0u);
    ArmPageEnd();
}

uint32_t OdoAudioDmaRing::Played() const {
    return static_cast<uint32_t>(scan_.PositionAt(clock_->Cycles()).ticks - page_start_tick_);
}

void OdoAudioDmaRing::Settle() {
    CatchUp();
    if (!running_) return;
    const uint32_t played = Played();
    if (played <= done_) return;
    OnTransfer(PageAddress(), done_, played);
    done_ = played;
}

uint32_t OdoAudioDmaRing::PageAddress() {
    return GetEffectivePa() + page_ * kPageBytes;
}

uint32_t OdoAudioDmaRing::Offset() const {
    if (!running_) return offset_;
    return page_ * kPageSamples + Played();
}

uint16_t OdoAudioDmaRing::LiveAddressLow() {
    return static_cast<uint16_t>(Load(kSlotDmaLow) + Offset() * sizeof(uint16_t));
}

void OdoAudioDmaRing::OnRateChange() {
    if (!running_) return;
    RequireScan(scan_.Rescale(clock_->Cycles(), clock_->ClockRate(), kSampleClock),
                "sample grid at the new core rate");
    ArmPageEnd();
}

void OdoAudioDmaRing::SaveState(StateWriter& w) {
    OdoDmaPointerPair::SaveState(w);
    const TickPosition at = running_ ? scan_.PositionAt(clock_->Cycles()) : TickPosition{};
    w.Write<uint32_t>("ring_running", running_ ? 1u : 0u);
    w.Write<uint32_t>("ring_offset", Offset());
    w.Write<uint64_t>("ring_phase", at.phase);
    w.Write<uint64_t>("ring_phase_den", at.phase_den);
}

void OdoAudioDmaRing::RestoreState(StateReader& r) {
    OdoDmaPointerPair::RestoreState(r);
    uint32_t running = 0, offset = 0;
    uint64_t phase = 0, phase_den = 0;
    r.Read("ring_running", running);
    r.Read("ring_offset", offset);
    r.Read("ring_phase", phase);
    r.Read("ring_phase_den", phase_den);
    ResetLine();
    if (running == 0u) {
        offset_ = offset;
        return;
    }
    if (!PlaceGrid(offset, phase, phase_den)) {
        r.Reject("odo audio: %s restored sample grid at %u, phase %llu/%llu, does not fit "
                 "this build's core rate", PortName(), offset,
                 static_cast<unsigned long long>(phase),
                 static_cast<unsigned long long>(phase_den));
    }
    running_ = true;
    ArmPageEnd();
}

void OdoAudioDmaRing::PostRestore() {
    if (!running_) return;
    OnStreamStart();
    OnPageStart(PageAddress(), done_);
}

}
