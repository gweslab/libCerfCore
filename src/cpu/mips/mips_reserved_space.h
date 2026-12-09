#pragma once

#include <cstdint>

#include <cerfcore/core/service.h>
#include <cerfengine/mips/mips_system_host.h>

namespace cerfcore {

class MipsReservedSpace : public Service {
public:
    using Service::Service;

    virtual cerfengine::MipsBusAnswer Answer(uint32_t pa, cerfengine::MipsAccess acc) = 0;
};

}
