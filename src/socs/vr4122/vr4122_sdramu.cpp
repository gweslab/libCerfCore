#include "../vr41xx/vr4122_layout_sdramu.h"

#include "vr4122_id.h"

namespace cerfcore {

namespace {

using cerf_reg_window_detail::ReadKind;
using cerf_reg_window_detail::RegWindowModel;
using cerf_reg_window_detail::WriteKind;

constexpr RegWindowModel kModel = {
    0x0F000400u,
    0x0Au,
    5u,
    false,
    {
        {},
        {},
        {ReadKind::kStored, WriteKind::kStored, 0x3FFFu, 0x0200u, 0xC000u},
        {},
        {},
    },
};

using Vr4122Sdramu = Vr4122LayoutSdramu<SocId::Vr4122, kModel>;

}

REGISTER_SERVICE(Vr4122Sdramu);

}
