#pragma once

#include "../reg_window_impl.h"

#include <cstdint>
#include <string_view>

namespace cerfcore {

namespace cerf_vr4122_layout_dcu_detail {

using cerf_reg_window_detail::ReadKind;
using cerf_reg_window_detail::RegWindowModel;
using cerf_reg_window_detail::WriteKind;

constexpr ReadKind  kRd = ReadKind::kStored;
constexpr WriteKind kWr = WriteKind::kStored;

inline constexpr RegWindowModel kModel = {
    0x0F000040u,
    0x20u,
    13u,
    true,
    {
        { kRd, kWr, 0x0001u, 0x0000u, 0x0000u },
        { kRd, kWr, 0x0000u, 0x0001u, 0x0000u },
        { kRd, kWr, 0x0001u, 0x0000u, 0x0000u },
        { kRd, kWr, 0x000Fu, 0x0000u, 0x0000u },
        { kRd, kWr, 0x0008u, 0x0000u, 0x0008u },
        { kRd, kWr, 0x0003u, 0x0000u, 0x0000u },
        { kRd, kWr, 0x000Fu, 0x0000u, 0x0000u },
        { kRd, kWr, 0x000Fu, 0x0000u, 0x0000u },
        { kRd, kWr, 0xFFFCu, 0x0000u, 0x0000u },
        { kRd, kWr, 0x0003u, 0x0000u, 0x0000u },
        { kRd, kWr, 0xFFFCu, 0x0000u, 0x0000u },
        { kRd, kWr, 0x0003u, 0x0000u, 0x0000u },
        { kRd, kWr, 0x0001u, 0x0000u, 0x0001u },
    },
};

}

template <const std::string_view& Soc>
using Vr4122LayoutDcu = cerf_reg_window_detail::RegWindowBase<Soc, cerf_vr4122_layout_dcu_detail::kModel>;

}
