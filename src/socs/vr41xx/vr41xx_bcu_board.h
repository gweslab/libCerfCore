#pragma once

#include <cerfcore/core/service.h>
#include "vr41xx_bcu_boot_write.h"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace cerfcore {

struct Vr41xxDramWiring {
    std::array<uint32_t, 4> bank_chip_bytes{};
};

struct Vr41xxRevision {
    uint8_t major = 0;
    uint8_t minor = 0;
};

class Vr41xxBcuBoard : public Service {
public:
    using Service::Service;

    bool Dbus32() const;

    virtual bool Sdram() const = 0;

    virtual std::optional<Vr41xxDramWiring> DramWiring() const = 0;

    virtual std::vector<Vr41xxBcuBootWrite> KernelEntryWrites() const = 0;

    virtual std::optional<Vr41xxRevision> Revision() const = 0;
};

}
