#pragma once

#include "../../peripherals/uart16550/uart16550.h"
#include "vr41xx_icu.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/socs/guest_cpu_reset.h>

#include <cstdint>
#include <string_view>

namespace cerfcore {

template <const std::string_view& Soc>
class Vr4122LayoutDsiu : public Uart16550 {
public:
    explicit Vr4122LayoutDsiu(CerfEmulator& emu)
        : Uart16550(emu, Config{.ier_mask = 0x0Fu, .irq_gate_mcr = 0u, .irq_gate_ier = 0u},
                    Clock{18432000u, 1u}) {}

    bool ShouldRegister() override { return emu_.Get<BoardContext>().GetSocId() == Soc; }

    uint32_t MmioBase() const override { return 0x0F000820u; }
    uint32_t MmioSize() const override { return 0x08u; }

    uint16_t ReadHalf(uint32_t addr) override {
        return static_cast<uint16_t>(ReadByte(addr) | (static_cast<uint16_t>(ReadByte(addr + 1u)) << 8));
    }
    void WriteHalf(uint32_t addr, uint16_t value) override {
        WriteByte(addr, static_cast<uint8_t>(value & 0xFFu));
        WriteByte(addr + 1u, static_cast<uint8_t>(value >> 8));
    }

    void ResetCore() { Serial16550::Reset(); }

protected:
    uint32_t    RegStride() const override { return 1u; }
    const char* Name() const override { return "DSIU"; }

    void SetInterruptLine(bool pending) override {
        emu_.Get<Vr41xxIcu>().SetDsiuSource(pending ? kDsiuIntr : 0u);
    }
    void OnLineReset(ResetLineKind) override { Serial16550::Reset(); }

private:
    static constexpr uint16_t kDsiuIntr = 1u << 11;
};

}
