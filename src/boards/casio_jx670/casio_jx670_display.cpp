#include "casio_jx670_display.h"

#include <cerfcore/core/byte_order.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/state/state_stream.h>

namespace cerfcore {

namespace {

constexpr uint32_t kOffPanelEnable = 0x0980u;

}

void CasioJx670Display::PowerOnRegisters() {
    draw_.PowerOn();
    blit_.PowerOn();
    pwm_.PowerOn();
    size_latch_.Reset();
}

void CasioJx670Display::Init(CerfEmulator& emu) {
    emu_ = &emu;
    fb_.assign(kFbSize, 0u);
    draw_.Init(emu, fb_.data(), kFbSize);
    blit_.Init(emu, fb_.data(), kFbSize);
}

bool CasioJx670Display::TryReadByte(uint32_t off, uint8_t& out) {
    if (!InFb(off)) return false;
    out = fb_[off - kFbOffset];
    return true;
}

bool CasioJx670Display::TryReadHalf(uint32_t off, uint16_t& out) {
    if (!InFb(off)) return false;
    out = cerf::le::U16(fb_.data(), off - kFbOffset);
    return true;
}

bool CasioJx670Display::TryReadWord(uint32_t off, uint32_t& out) {
    if (InFb(off)) {
        out = cerf::le::U32(fb_.data(), off - kFbOffset);
        return true;
    }
    if (blit_.Read(off, out) == CasioCompanionBlockCopy::Access::kHandled) return true;
    if (draw_.Read(off, out) == CasioCompanionDrawEngine::Access::kHandled) return true;
    return pwm_.Read(off, out) == CasioCompanionPwm::Access::kHandled;
}

bool CasioJx670Display::TryWriteByte(uint32_t off, uint8_t value) {
    if (!InFb(off)) return false;
    fb_[off - kFbOffset] = value;
    return true;
}

bool CasioJx670Display::TryWriteHalf(uint32_t off, uint16_t value) {
    if (!InFb(off)) return false;
    cerf::le::Put16(fb_.data() + (off - kFbOffset), value);
    return true;
}

bool CasioJx670Display::TryWriteWord(uint32_t off, uint32_t value) {
    if (InFb(off)) {
        cerf::le::Put32(fb_.data() + (off - kFbOffset), value);
        return true;
    }
    switch (pwm_.Write(off, value)) {
        case CasioCompanionPwm::Access::kHandled:
            if (off == kOffPanelEnable) MaybePublishDisplaySize();
            return true;
        case CasioCompanionPwm::Access::kRejected: return false;
        case CasioCompanionPwm::Access::kNotMine:  break;
    }
    if (blit_.Write(off, value) == CasioCompanionBlockCopy::Access::kHandled) return true;
    return draw_.Write(off, value) == CasioCompanionDrawEngine::Access::kHandled;
}

void CasioJx670Display::MaybePublishDisplaySize() {
    size_latch_.PublishOnce(*emu_, IsDisplayEnabled());
}

void CasioJx670Display::SaveState(StateWriter& w) const {
    w.WriteBytes("fb", fb_.data(), fb_.size());
    blit_.SaveState(w);
    draw_.SaveState(w);
    pwm_.SaveState(w);
    size_latch_.SaveState(w);
}

void CasioJx670Display::RestoreState(StateReader& r) {
    r.ReadBytes("fb", fb_.data(), fb_.size());
    blit_.RestoreState(r);
    draw_.RestoreState(r);
    pwm_.RestoreState(r);
    size_latch_.RestoreState(r);
}

}
