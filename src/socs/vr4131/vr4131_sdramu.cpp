#include "../vr41xx/vr4122_layout_sdramu.h"

#include "vr4131_id.h"

namespace cerfcore {

namespace {

using cerf_reg_window_detail::ReadKind;
using cerf_reg_window_detail::RegWindowModel;
using cerf_reg_window_detail::WriteKind;

constexpr RegWindowModel kModel = {
    0x0F000400u,
    0x0Au,
    5u,
    true,
    {
        {ReadKind::kStored, WriteKind::kStored, 0x8070u, 0x8039u, 0x7F80u},
        {ReadKind::kFatal, WriteKind::kStored, 0x0F77u, 0x2944u, 0xD088u},
        {ReadKind::kStored, WriteKind::kStored, 0x3FFFu, 0x0200u, 0xC000u},
        {ReadKind::kSampled, WriteKind::kHooked, 0x3FFFu, 0x0001u, 0xC000u},
        {ReadKind::kStored, WriteKind::kStored, 0x7777u, 0x0000u, 0x8888u},
    },
};

using Vr4131Sdramu = Vr4122LayoutSdramu<SocId::Vr4131, kModel>;

}

REGISTER_SERVICE(Vr4131Sdramu);

}
