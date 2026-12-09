#include "../vr41xx/vr41xx_reserved_space_impl.h"
#include "vr4101_id.h"

#include <array>

namespace cerfcore {

namespace {

constexpr std::array<Vr41xxReservedRange, 3> kVr4101Reserved = {{
    {0x04000000u, 0x09FFFFFFu},
    {0x0C000000u, 0x13FFFFFFu},
    {0x19000000u, 0x1EFFFFFFu},
}};

using Vr4101ReservedSpace = Vr41xxReservedSpace<SocId::Vr4101, kVr4101Reserved>;

}

REGISTER_SERVICE_AS(Vr4101ReservedSpace, MipsReservedSpace);

}
