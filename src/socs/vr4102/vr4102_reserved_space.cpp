#include "../vr41xx/vr41xx_reserved_space_impl.h"
#include "vr4102_id.h"

#include <array>

namespace cerfcore {

namespace {

constexpr std::array<Vr41xxReservedRange, 2> kVr4102Reserved = {{
    {0x04000000u, 0x09FFFFFFu},
    {0x0C000000u, 0x0FFFFFFFu},
}};

using Vr4102ReservedSpace = Vr41xxReservedSpace<SocId::Vr4102, kVr4102Reserved>;

}

REGISTER_SERVICE_AS(Vr4102ReservedSpace, MipsReservedSpace);

}
