#include "../vr41xx/vr41xx_reserved_space_impl.h"
#include "vr4111_id.h"

#include <array>

namespace cerfcore {

namespace {

constexpr std::array<Vr41xxReservedRange, 2> kVr4111Reserved = {{
    {0x04000000u, 0x09FFFFFFu},
    {0x0C000000u, 0x0FFFFFFFu},
}};

using Vr4111ReservedSpace = Vr41xxReservedSpace<SocId::Vr4111, kVr4111Reserved>;

}

REGISTER_SERVICE_AS(Vr4111ReservedSpace, MipsReservedSpace);

}
