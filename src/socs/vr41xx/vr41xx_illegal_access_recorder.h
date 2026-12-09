#pragma once

#include <cstdint>

#include <cerfcore/core/service.h>
#include <cerfengine/mips/mips_system_host.h>

namespace cerfcore {

class Vr41xxIllegalAccessRecorder : public Service {
public:
    using Service::Service;

    virtual void Record(uint32_t pa, cerfengine::MipsAccess acc) = 0;
};

}
