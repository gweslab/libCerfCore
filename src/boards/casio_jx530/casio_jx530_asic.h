#pragma once

#include <cerfcore/peripherals/peripheral_base.h>

#include "../../lcd/display_size_latch.h"
#include "../../peripherals/casio_companion_pwm/casio_companion_pwm.h"

#include <cstdint>
#include <mutex>
#include <vector>

namespace cerfcore {

class CasioJx530Audio;
class CasioJx530Graphics;
class CasioJx530Interrupts;

class CasioJx530Asic : public Peripheral {
public:
    using Peripheral::Peripheral;

    bool ShouldRegister() override;
    void OnReady() override;

    uint32_t MmioBase() const override { return kBase; }
    uint32_t MmioSize() const override { return kWindowSize; }

    uint8_t  ReadByte (uint32_t addr) override;
    uint16_t ReadHalf (uint32_t addr) override;
    uint32_t ReadWord (uint32_t addr) override;
    void     WriteByte(uint32_t addr, uint8_t  value) override;
    void     WriteHalf(uint32_t addr, uint16_t value) override;
    void     WriteWord(uint32_t addr, uint32_t value) override;

    void SaveState(StateWriter& w) override;
    void RestoreState(StateReader& r) override;
    void PostRestore() override;

    bool IsDisplayEnabled() const;

    static constexpr uint32_t kVisibleW   = 240u;
    static constexpr uint32_t kVisibleH   = 320u;
    static constexpr uint32_t kPitchBytes = 512u;

    const uint8_t* FbBytes() const;

    uint32_t CopyMemoryOut(uint32_t pa, uint8_t* dst, uint32_t size) const;
    uint8_t* MemorySpan(uint32_t memory_offset, uint32_t size);

private:
    static constexpr uint32_t kBase       = 0x0A000000u;
    static constexpr uint32_t kWindowSize = 0x01000000u;
    static constexpr uint32_t kVramOffset = 0x00200000u;
    static constexpr uint32_t kVramSize   = 0x00200000u;

    static constexpr uint32_t kWordOffsets[] = {
        0x0900u, 0x0904u, 0x0908u, 0x090Cu, 0x0910u,
        0x1100u, 0x1104u, 0x1108u, 0x110Cu, 0x1110u, 0x1114u,
        0x1184u, 0x118Cu, 0x1190u, 0x1194u, 0x1198u, 0x119Cu,
    };
    struct ReadableWord {
        uint32_t offset;
        uint32_t writable;
    };
    static constexpr ReadableWord kReadableWords[] = {
        {0x0900u, 0x07FFu}, {0x0904u, 0x007Fu}, {0x1110u, 0x0001u}, {0x1198u, 0x0003u},
    };
    static constexpr uint32_t kHalfWriteOffsets[] = {0x1104u};
    static constexpr uint32_t kWordCount          = sizeof(kWordOffsets) / sizeof(kWordOffsets[0]);
    static constexpr uint32_t kIdxLcdCtrl         = 0u;
    static constexpr uint32_t kLcdCtrlDisplayOn   = 0x0400u;
    static constexpr uint32_t kLcdCtrlStart       = 0x03FFu;
    static constexpr uint32_t kLcdStartShift      = 11u;

    static constexpr uint32_t kOffChargeStatus = 0x1004u;
    static constexpr uint16_t kChargeLatch     = 0x0002u;
    static constexpr uint16_t kChargeComplete  = 0x0004u;

    void        Reset();
    static int  WordIndex(uint32_t off);
    static const ReadableWord* FindReadable(uint32_t off);
    static uint32_t            FrameStart(uint32_t lcd_ctrl) { return (lcd_ctrl & kLcdCtrlStart) << kLcdStartShift; }
    static bool HalfWritable(uint32_t off);
    static bool InVram(uint32_t off, uint32_t width) {
        return off >= kVramOffset && off - kVramOffset <= kVramSize && width <= kVramSize - (off - kVramOffset);
    }

    mutable std::mutex    lock_;
    uint32_t              word_reg_[kWordCount] = {};
    CasioCompanionPwm     pwm_;
    uint16_t              charge_latch_         = 0;
    std::vector<uint8_t>  vram_;
    CasioJx530Audio*      audio_                = nullptr;
    CasioJx530Graphics*   graphics_             = nullptr;
    CasioJx530Interrupts* interrupts_           = nullptr;
    DisplaySizeLatch      size_latch_;
};

}
