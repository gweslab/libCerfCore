#pragma once

#include "../reg_window_impl.h"

#include <cstdint>
#include <string_view>

namespace cerfcore {

namespace cerf_vr4122_layout_dmaau_detail {

using cerf_reg_window_detail::ReadKind;
using cerf_reg_window_detail::RegWindowModel;
using cerf_reg_window_detail::WriteKind;

constexpr ReadKind  kRd = ReadKind::kStored;
constexpr WriteKind kWr = WriteKind::kStored;

inline constexpr RegWindowModel kModel = {
    0x0F000020u,
    0x20u,
    12u,
    true,
    {
        { kRd, kWr, 0xFFFCu, 0xF800u, 0u },
        { kRd, kWr, 0x07FFu, 0x01FFu, 0u },
        { kRd, kWr, 0x07FCu, 0xF800u, 0u },
        { kRd, kWr, 0x0000u, 0x01FFu, 0u },
        { kRd, kWr, 0xFFFFu, 0xF800u, 0u },
        { kRd, kWr, 0x07FFu, 0x01FFu, 0u },
        { kRd, kWr, 0x07FCu, 0xF800u, 0u },
        { kRd, kWr, 0x0000u, 0x01FFu, 0u },
        { kRd, kWr, 0xFFFFu, 0xF800u, 0u },
        { kRd, kWr, 0x07FFu, 0x01FFu, 0u },
        { kRd, kWr, 0x0FFFu, 0xF800u, 0u },
        { kRd, kWr, 0x0000u, 0x01FFu, 0u },
    },
};

}

template <const std::string_view& Soc>
using Vr4122LayoutDmaau = cerf_reg_window_detail::RegWindowBase<Soc, cerf_vr4122_layout_dmaau_detail::kModel>;

}
