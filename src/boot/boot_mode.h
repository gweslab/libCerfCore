#pragma once

#include <cerfcore/core/service.h>

#include <cstdint>

namespace cerfcore {

struct ColdEntry {
    enum class Kind : uint8_t { kResetVector, kPhysical, kKernelVirtual };

    Kind     kind     = Kind::kResetVector;
    uint32_t address  = 0;
    uint32_t stack_pa = 0;
};

class BootMode : public Service {
public:
    using Service::Service;

    void OnReady() override;

    virtual ColdEntry Entry() = 0;
};

}
