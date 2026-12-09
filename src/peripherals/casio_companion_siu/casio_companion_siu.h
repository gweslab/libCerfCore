#pragma once

#include "../uart16550/uart16550.h"
#include "casio_companion_siu_control.h"

#include <cstdint>

namespace cerfcore {

class CasioCompanionSiu : public Uart16550 {
public:
    explicit CasioCompanionSiu(CerfEmulator& emu);

    uint32_t MmioBase() const override { return kCompanionBase + kControlOffset; }
    uint32_t MmioSize() const override { return kUartOffset + 8u * kStride - kControlOffset; }

    uint8_t  ReadByte(uint32_t addr) override;
    void     WriteByte(uint32_t addr, uint8_t value) override;
    uint32_t ReadWord(uint32_t addr) override;
    void     WriteWord(uint32_t addr, uint32_t value) override;

    void SaveState(StateWriter& w) override;
    void RestoreState(StateReader& r) override;

protected:
    uint32_t    RegBase() const override { return kCompanionBase + kUartOffset; }
    uint32_t    RegStride() const override { return kStride; }
    const char* Name() const override { return "CompanionSIU"; }

    void OnLineReset(ResetLineKind kind) override;

private:
    static constexpr uint32_t kCompanionBase = 0x0A000000u;
    static constexpr uint32_t kControlOffset = 0x8600u;
    static constexpr uint32_t kUartOffset    = 0x8680u;
    static constexpr uint32_t kStride        = 4u;
    static constexpr uint32_t kClockHz       = 18432000u;

    bool InUart(uint32_t addr) const { return addr >= RegBase(); }
    bool OnRegister(uint32_t addr) const { return (addr - RegBase()) % kStride == 0u; }

    CasioCompanionSiuControl control_;
};

}
