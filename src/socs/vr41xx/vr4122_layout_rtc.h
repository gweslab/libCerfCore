#pragma once

#include "vr41xx_rtc.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>

#include <cstdint>
#include <string_view>

namespace cerfcore {

template <const std::string_view& Soc>
class Vr4122LayoutRtc : public Vr41xxRtc {
public:
    using Vr41xxRtc::Vr41xxRtc;

    bool ShouldRegister() override { return emu_.Get<BoardContext>().GetSocId() == Soc; }

    uint32_t MmioBase() const override { return 0x0F000100u; }
    uint32_t MmioSize() const override { return 0x40u; }

    uint16_t ReadHalf(uint32_t addr) override {
        const uint32_t off = addr - MmioBase();
        if (off >= kRtc2Offset) return ReadHalf2(off - kRtc2Offset);
        return Vr41xxRtc::ReadHalf(addr);
    }

    void WriteHalf(uint32_t addr, uint16_t value) override {
        const uint32_t off = addr - MmioBase();
        if (off >= kRtc2Offset) {
            WriteHalf2(off - kRtc2Offset, value);
            return;
        }
        Vr41xxRtc::WriteHalf(addr, value);
    }

private:
    static constexpr uint32_t kRtc2Offset = 0x20u;
};

}
