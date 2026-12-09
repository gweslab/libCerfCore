#pragma once

#include <cerfcore/core/service.h>

namespace cerfcore {

class SmallPageNandFlash;

class NecUpd89041NandChip : public Service {
public:
    using Service::Service;

    virtual SmallPageNandFlash& Chip() = 0;
};

}
