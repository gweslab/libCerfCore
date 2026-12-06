#pragma once

#include "../pxa2xx/pxa2xx_uart16550.h"

#include <cerfcore/boards/board_context.h>
#include "pxa270_id.h"
#include <cerfcore/core/cerf_emulator.h>

#include <algorithm>
#include <cstdint>

namespace cerfcore {

class Pxa27xUart16550 : public Pxa2xxUart16550 {
public:
    explicit Pxa27xUart16550(CerfEmulator& emu)
        : Pxa2xxUart16550(emu, Config{
              /* Intel PXA27x Developer's Manual 280000-001 Table 10-8 (page 10-16)
                 IER: bits 31:8 reserved, bits 7:0 DMAE, UUE, NRZE, RTOIE, MIE,
                 RLSE, TIE, RAVIE. */
              .ier_mask = 0xFFu,
              /* Table 10-18 (page 10-30) MCR bit 3 OUT2: "OUT2 connects the UART's
                 interrupt output to the interrupt controller unit. When LOOP is
                 clear: 0 = UART interrupt is disabled." */
              .irq_gate_mcr = 0x08u,
              /* Table 10-8 IER bit 6 UUE: "0 = The unit is disabled." */
              .irq_gate_ier = 0x40u,
              /* Table 10-12 (page 10-21) FCR bits 7:6 ITL: "0b00 = 1 byte or more
                 in FIFO causes interrupt", 0b01 = 8, 0b10 = 16, 0b11 = 32. */
              .rx_trigger = {1u, 8u, 16u, 32u},
              /* Table 10-8 IER bit 4 RTOIE: "Receiver Time-Out Interrupt Enable
                 (Source IIR[TOD])". */
              .cti_ier_bit = 0x10u,
              .divisor_reset = 0x0002u,
          }, Clock{312000000u, 21u}) {}

    bool ShouldRegister() override {
        auto* bd = emu_.TryGet<BoardContext>();
        return bd && bd->GetSocId() == SocId::Pxa270;
    }

    uint16_t ReadHalf(uint32_t addr) override {
        if (addr == MmioBase()) return static_cast<uint16_t>(ReadFifo(2u));
        return Pxa2xxUart16550::ReadHalf(addr);
    }

    uint32_t ReadWord(uint32_t addr) override {
        if (addr == MmioBase()) return ReadFifo(4u);
        return Pxa2xxUart16550::ReadWord(addr);
    }

    void WriteHalf(uint32_t addr, uint16_t value) override {
        if (addr == MmioBase()) WriteFifo(value, 2u);
        else Pxa2xxUart16550::WriteHalf(addr, value);
    }

    void WriteWord(uint32_t addr, uint32_t value) override {
        if (addr == MmioBase()) WriteFifo(value, 4u);
        else Pxa2xxUart16550::WriteWord(addr, value);
    }

    uint8_t ReadByte(uint32_t addr) override {
        if (addr == MmioBase()) return ReadReg8(0u);
        return Pxa2xxUart16550::ReadByte(addr);
    }

    void WriteByte(uint32_t addr, uint8_t value) override {
        if (addr == MmioBase()) WriteReg8(0u, value);
        else Pxa2xxUart16550::WriteByte(addr, value);
    }

protected:
    uint32_t ReadExtReg(uint32_t idx) override {
        // PXA27x Developer's Manual, section 10.6.7: six-bit receive byte count.
        if (idx == kFor) return static_cast<uint32_t>(std::min<size_t>(RxOccupancy(), 63u));
        if (idx == kAbr || idx == kAcr) return 0u;
        return Pxa2xxUart16550::ReadExtReg(idx);
    }

    void WriteExtReg(uint32_t idx, uint32_t value) override {
        // Tables 10-14 and 10-15: ABR zero disables auto-baud and its
        // interrupt. ACR remains at its reset count while detection is inactive.
        if (idx == kAbr && (value & kAbrMask) == 0u) return;
        Pxa2xxUart16550::WriteExtReg(idx, value);
    }

private:
    // Section 10.5.5: PIO accesses transfer one, two or four little-endian
    // FIFO bytes when FCR[BUS] is set and the FIFOs are enabled.
    uint32_t ReadFifo(unsigned bytes) {
        if (!PackedFifoAccess(kFifoBusSelect)) return ReadReg8(0u);
        const auto available = std::min<size_t>(RxOccupancy(), bytes);
        uint32_t word = 0;
        for (size_t i = 0; i < available; ++i)
            word |= static_cast<uint32_t>(ReadReg8(0u)) << (i * 8u);
        return word;
    }

    void WriteFifo(uint32_t word, unsigned bytes) {
        if (!PackedFifoAccess(kFifoBusSelect)) bytes = 1u;
        for (unsigned i = 0; i < bytes; ++i)
            WriteReg8(0u, static_cast<uint8_t>(word >> (i * 8u)));
    }

    static constexpr uint8_t kFifoBusSelect = 1u << 5;
    static constexpr uint32_t kFor = 0x24u / 4u;
    static constexpr uint32_t kAbr = 0x28u / 4u;
    static constexpr uint32_t kAcr = 0x2Cu / 4u;
    static constexpr uint32_t kAbrMask = 0xFu;
};

}
