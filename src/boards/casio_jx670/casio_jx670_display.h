#pragma once

#include "../../lcd/display_size_latch.h"
#include "../../peripherals/casio_companion_graphics/casio_companion_block_copy.h"
#include "../../peripherals/casio_companion_graphics/casio_companion_draw_engine.h"
#include "../../peripherals/casio_companion_pwm/casio_companion_pwm.h"

#include <cstdint>
#include <vector>

namespace cerfcore {

class CerfEmulator;
class StateWriter;
class StateReader;

class CasioJx670Display {
public:
    void Init(CerfEmulator& emu);
    void PowerOnRegisters();

    bool TryReadByte (uint32_t off, uint8_t&  out);
    bool TryReadHalf (uint32_t off, uint16_t& out);
    bool TryReadWord (uint32_t off, uint32_t& out);
    bool TryWriteByte(uint32_t off, uint8_t   value);
    bool TryWriteHalf(uint32_t off, uint16_t  value);
    bool TryWriteWord(uint32_t off, uint32_t  value);

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

    bool IsDisplayEnabled() const { return pwm_.ChannelEnabled(0u); }

    uint32_t GuestW()      const { return 240u; }
    uint32_t GuestH()      const { return 320u; }
    uint32_t StrideBytes() const { return CasioCompanionDrawEngine::kStrideBytes; }
    const uint8_t* FbBytes() const { return fb_.data(); }

private:
    static constexpr uint32_t kFbOffset = 0x00200000u;
    static constexpr uint32_t kFbSize   = 0x00040000u;

    bool InFb(uint32_t off) const { return off >= kFbOffset && off < kFbOffset + kFbSize; }
    void MaybePublishDisplaySize();

    CerfEmulator* emu_ = nullptr;
    std::vector<uint8_t> fb_;
    CasioCompanionDrawEngine draw_;
    CasioCompanionBlockCopy  blit_;
    CasioCompanionPwm pwm_;
    DisplaySizeLatch size_latch_;
};

}
