#pragma once

#include "vr41xx_cmu_window.h"
#include "../reg_window_impl.h"

#include <cstdint>
#include <string_view>

namespace cerfcore {

inline constexpr cerf_reg_window_detail::RegWindowModel kVr4122LayoutCmuModel = {
    0x0F000060u,
    0x20u,
    1u,
    false,
    {
        {cerf_reg_window_detail::ReadKind::kStored, cerf_reg_window_detail::WriteKind::kStored, 0x3DD2u, 0x0000u},
    },
};

template <const std::string_view& Soc>
using Vr4122LayoutCmu = Vr41xxCmuWindow<Soc, kVr4122LayoutCmuModel>;

}
