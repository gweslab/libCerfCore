#include "../vr41xx/vr41xx_reserved_space_impl.h"
#include "vr4121_id.h"

#include <array>

namespace cerfcore {

namespace {

constexpr std::array<Vr41xxReservedRange, 2> kVr4121Reserved = {{
    {0x04000000u, 0x09FFFFFFu},
    {0x0D000000u, 0x0FFFFFFFu},
}};

using Vr4121ReservedSpace = Vr41xxReservedSpace<SocId::Vr4121, kVr4121Reserved>;

}

REGISTER_SERVICE_AS(Vr4121ReservedSpace, MipsReservedSpace);

}
