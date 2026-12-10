#include "../vr41xx/vr4122_layout_pmu.h"
#include "../vr41xx/vr41xx_wide_access.h"

#include "vr4131_id.h"

namespace cerfcore {

namespace {

using Vr4131Pmu = Vr41xxWideAsHalves<Vr4122LayoutPmu<SocId::Vr4131, true>>;

}

REGISTER_SERVICE_AS(Vr4131Pmu, Vr41xxPmu);

}
