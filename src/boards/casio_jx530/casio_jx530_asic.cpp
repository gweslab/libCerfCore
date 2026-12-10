#include "casio_jx530_asic.h"

#include <cerfcore/core/byte_order.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/state_stream.h>
#include "../../core/board_parts.h"
#include "../../peripherals/peripheral_dispatcher.h"
#include "casio_jx530_audio.h"
#include "casio_jx530_battery.h"
#include "casio_jx530_graphics.h"
#include "casio_jx530_interrupts.h"
#include "casio_jx530_lcd_controller_part_id.h"

#include <algorithm>
#include <cstring>
#include <iterator>

namespace cerfcore {

REGISTER_SERVICE(CasioJx530Asic);

bool CasioJx530Asic::ShouldRegister() { return emu_.Get<BoardParts>().Has(PartId::CasioJx530LcdController); }

void CasioJx530Asic::OnReady() {
    vram_.assign(kVramSize, 0u);
    audio_      = &emu_.Get<CasioJx530Audio>();
    graphics_   = &emu_.Get<CasioJx530Graphics>();
    interrupts_ = &emu_.Get<CasioJx530Interrupts>();
    emu_.Get<PeripheralDispatcher>().Register(this);
    emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind) { Reset(); });
}

void CasioJx530Asic::Reset() {
    {
        std::lock_guard<std::mutex> lk(lock_);
        std::fill(std::begin(word_reg_), std::end(word_reg_), 0u);
        pwm_.PowerOn();
        charge_latch_ = 0u;
    }
    size_latch_.Reset();
}

int CasioJx530Asic::WordIndex(uint32_t off) {
    for (uint32_t i = 0; i < kWordCount; ++i) {
        if (kWordOffsets[i] == off) return static_cast<int>(i);
    }
    return -1;
}

const CasioJx530Asic::ReadableWord* CasioJx530Asic::FindReadable(uint32_t off) {
    for (const ReadableWord& readable : kReadableWords) {
        if (readable.offset == off) return &readable;
    }
    return nullptr;
}

const uint8_t* CasioJx530Asic::FbBytes() const {
    std::lock_guard<std::mutex> lk(lock_);
    return vram_.data() + FrameStart(word_reg_[kIdxLcdCtrl]);
}

bool CasioJx530Asic::HalfWritable(uint32_t off) {
    for (uint32_t writable : kHalfWriteOffsets) {
        if (writable == off) return true;
    }
    return false;
}

bool CasioJx530Asic::IsDisplayEnabled() const {
    std::lock_guard<std::mutex> lk(lock_);
    return (word_reg_[kIdxLcdCtrl] & kLcdCtrlDisplayOn) != 0u;
}

uint32_t CasioJx530Asic::CopyMemoryOut(uint32_t pa, uint8_t* dst, uint32_t size) const {
    const uint32_t off = pa - kBase;
    if (pa < kBase || !InVram(off, size)) return 0u;
    std::memcpy(dst, vram_.data() + (off - kVramOffset), size);
    return size;
}

uint8_t* CasioJx530Asic::MemorySpan(uint32_t memory_offset, uint32_t size) {
    if (memory_offset > kVramSize || size > kVramSize - memory_offset) return nullptr;
    return vram_.data() + memory_offset;
}

uint8_t CasioJx530Asic::ReadByte(uint32_t addr) {
    const uint32_t off = addr - kBase;
    if (InVram(off, 1u)) return vram_[off - kVramOffset];
    HaltUnsupportedAccess("ReadByte", addr, 0u);
}

uint16_t CasioJx530Asic::ReadHalf(uint32_t addr) {
    const uint32_t off = addr - kBase;
    if (InVram(off, 2u)) return cerf::le::U16(vram_.data(), off - kVramOffset);
    if (audio_->Owns(off)) {
        uint16_t value = 0u;
        if (!audio_->ReadHalf(off, value)) HaltUnsupportedAccess("ReadHalf", addr, 0u);
        return value;
    }
    if (off == kOffChargeStatus) {
        const uint16_t complete = emu_.Get<CasioJx530Battery>().ChargeComplete() ? kChargeComplete : 0u;
        std::lock_guard<std::mutex> lk(lock_);
        return static_cast<uint16_t>(charge_latch_ | complete);
    }
    HaltUnsupportedAccess("ReadHalf", addr, 0u);
}

uint32_t CasioJx530Asic::ReadWord(uint32_t addr) {
    const uint32_t off = addr - kBase;
    if (InVram(off, 4u)) return cerf::le::U32(vram_.data(), off - kVramOffset);
    if (CasioJx530Interrupts::Owns(off)) {
        uint32_t value = 0u;
        if (!interrupts_->ReadWord(off, value)) HaltUnsupportedAccess("ReadWord", addr, 0u);
        return value;
    }
    if (CasioJx530Graphics::Owns(off)) {
        uint32_t value = 0u;
        if (!graphics_->ReadWord(off, value)) HaltUnsupportedAccess("ReadWord", addr, 0u);
        return value;
    }
    std::lock_guard<std::mutex> lk(lock_);
    uint32_t value = 0u;
    switch (pwm_.Read(off, value)) {
        case CasioCompanionPwm::Access::kHandled:  return value;
        case CasioCompanionPwm::Access::kRejected: HaltUnsupportedAccess("ReadWord", addr, 0u);
        case CasioCompanionPwm::Access::kNotMine:  break;
    }
    const int i = WordIndex(off);
    if (i < 0 || FindReadable(off) == nullptr) HaltUnsupportedAccess("ReadWord", addr, 0u);
    return word_reg_[i];
}

void CasioJx530Asic::WriteByte(uint32_t addr, uint8_t value) {
    const uint32_t off = addr - kBase;
    if (!InVram(off, 1u)) HaltUnsupportedAccess("WriteByte", addr, value);
    vram_[off - kVramOffset] = value;
}

void CasioJx530Asic::WriteHalf(uint32_t addr, uint16_t value) {
    const uint32_t off = addr - kBase;
    if (InVram(off, 2u)) {
        cerf::le::Put16(vram_.data() + (off - kVramOffset), value);
        return;
    }
    if (CasioJx530Interrupts::Owns(off)) {
        if (!interrupts_->Write(off, value)) HaltUnsupportedAccess("WriteHalf", addr, value);
        return;
    }
    if (audio_->Owns(off)) {
        if (!audio_->WriteHalf(off, value)) HaltUnsupportedAccess("WriteHalf", addr, value);
        return;
    }
    if (off == kOffChargeStatus && (value & ~(kChargeLatch | kChargeComplete)) == 0u) {
        std::lock_guard<std::mutex> lk(lock_);
        charge_latch_ = static_cast<uint16_t>(value & kChargeLatch);
        return;
    }
    if (HalfWritable(off)) {
        std::lock_guard<std::mutex> lk(lock_);
        uint32_t& reg = word_reg_[WordIndex(off)];
        reg           = (reg & 0xFFFF0000u) | value;
        return;
    }
    HaltUnsupportedAccess("WriteHalf", addr, value);
}

void CasioJx530Asic::WriteWord(uint32_t addr, uint32_t value) {
    const uint32_t off = addr - kBase;
    if (InVram(off, 4u)) {
        cerf::le::Put32(vram_.data() + (off - kVramOffset), value);
        return;
    }
    if (CasioJx530Interrupts::Owns(off)) {
        if (!interrupts_->Write(off, value)) HaltUnsupportedAccess("WriteWord", addr, value);
        return;
    }
    if (CasioJx530Graphics::Owns(off)) {
        if (!graphics_->WriteWord(off, value)) HaltUnsupportedAccess("WriteWord", addr, value);
        return;
    }
    {
        std::lock_guard<std::mutex> lk(lock_);
        switch (pwm_.Write(off, value)) {
            case CasioCompanionPwm::Access::kHandled:  return;
            case CasioCompanionPwm::Access::kRejected: HaltUnsupportedAccess("WriteWord", addr, value);
            case CasioCompanionPwm::Access::kNotMine:  break;
        }
    }
    const int i = WordIndex(off);
    if (i < 0) HaltUnsupportedAccess("WriteWord", addr, value);
    if (const ReadableWord* readable = FindReadable(off); readable != nullptr && (value & ~readable->writable) != 0u) {
        HaltUnsupportedAccess("WriteWord", addr, value);
    }
    if (static_cast<uint32_t>(i) == kIdxLcdCtrl && FrameStart(value) + kVisibleH * kPitchBytes > kVramSize) {
        HaltUnsupportedAccess("WriteWord", addr, value);
    }
    bool display_on = false;
    {
        std::lock_guard<std::mutex> lk(lock_);
        word_reg_[i] = value;
        display_on   = (word_reg_[kIdxLcdCtrl] & kLcdCtrlDisplayOn) != 0u;
    }
    if (static_cast<uint32_t>(i) == kIdxLcdCtrl) size_latch_.PublishOnce(emu_, display_on);
}

void CasioJx530Asic::SaveState(StateWriter& w) {
    {
        std::lock_guard<std::mutex> lk(lock_);
        w.WriteBytes("word_reg", word_reg_, sizeof(word_reg_));
        pwm_.SaveState(w);
        w.Write("charge_latch", charge_latch_);
        size_latch_.SaveState(w);
    }
    w.WriteBytes("vram", vram_.data(), vram_.size());
    graphics_->SaveState(w);
    interrupts_->SaveState(w);
    audio_->SaveState(w);
}

void CasioJx530Asic::RestoreState(StateReader& r) {
    {
        std::lock_guard<std::mutex> lk(lock_);
        r.ReadBytes("word_reg", word_reg_, sizeof(word_reg_));
        pwm_.RestoreState(r);
        r.Read("charge_latch", charge_latch_);
        size_latch_.RestoreState(r);
    }
    r.ReadBytes("vram", vram_.data(), vram_.size());
    graphics_->RestoreState(r);
    interrupts_->RestoreState(r);
    audio_->RestoreState(r);
}

void CasioJx530Asic::PostRestore() {
    interrupts_->PostRestore();
    audio_->PostRestore();
}

}
