#include "../vr41xx/vr4122_layout_pmu.h"

#include "vr4122_id.h"

namespace cerfcore {

namespace {

using Vr4122Pmu = Vr4122LayoutPmu<SocId::Vr4122>;

}

REGISTER_SERVICE_AS(Vr4122Pmu, Vr41xxPmu);

}
