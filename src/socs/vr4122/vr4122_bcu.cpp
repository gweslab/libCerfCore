#include "../vr41xx/vr4122_layout_bcu.h"

#include "vr4122_id.h"

namespace cerfcore {

namespace {

using cerf_reg_window_detail::ReadKind;
using cerf_reg_window_detail::RegWindowModel;
using cerf_reg_window_detail::WriteKind;

constexpr RegWindowModel kModel = {
    0x0F000000u,
    0x20u,
    16u,
    false,
    {
        {ReadKind::kStored, WriteKind::kStored, 0x3554u, 0x0000u, 0xCAABu},
        {},
        {},
        {},
        {},
        {},
        {},
        {},
        {ReadKind::kSampled, WriteKind::kFatal},
        {},
        {ReadKind::kSampled, WriteKind::kFatal},
    },
};

using Vr4122Bcu = Vr4122LayoutBcu<SocId::Vr4122, kModel, 0x4000u>;

}

REGISTER_SERVICE(Vr4122Bcu);

}
