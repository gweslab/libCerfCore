#pragma once

#include "vr4122_layout_dsiu.h"
#include "vr41xx_siu_reset_csel.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>

#include <cstdint>
#include <string_view>

namespace cerfcore {

template <const std::string_view& Soc>
class Vr4122LayoutSiu : public Vr41xxSiuResetCsel {
public:
    using Vr41xxSiuResetCsel::Vr41xxSiuResetCsel;

    bool ShouldRegister() override { return emu_.Get<BoardContext>().GetSocId() == Soc; }

    uint32_t MmioBase() const override { return 0x0F000800u; }

protected:
    uint8_t SiuResetWritable() const override { return kSiuReset | kDsiuReset; }
    void    ApplySiuReset(uint8_t sreset) override {
        if (sreset & kSiuReset) Serial16550::Reset();
        if (sreset & kDsiuReset) emu_.Get<Vr4122LayoutDsiu<Soc>>().ResetCore();
    }

private:
    static constexpr uint8_t kSiuReset  = 0x01u;
    static constexpr uint8_t kDsiuReset = 0x02u;
};

}
