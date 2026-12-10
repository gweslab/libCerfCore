#include "../vr41xx/vr41xx_fir_impl.h"
#include "vr4131_id.h"

namespace cerfcore {

namespace {

constexpr cerf_reg_window_detail::RegWindowModel kVr4131FirModel =
    cerf_vr41xx_fir_detail::FirModel(0x0F000840u, 0x0000u, false);

class Vr4131Fir : public cerf_vr41xx_fir_detail::Vr41xxFirBase<SocId::Vr4131, kVr4131FirModel> {
public:
    using Vr41xxFirBase::Vr41xxFirBase;
};

}

REGISTER_SERVICE(Vr4131Fir);

}
