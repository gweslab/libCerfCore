#pragma once

#include <cerfcore/core/service.h>

#include <cstdint>

namespace cerfcore {

class CasioCompanionBatteryGauge : public Service {
public:
    using Service::Service;

    virtual uint16_t MainCellSample(int charge_percent) const = 0;
    virtual uint16_t BackupCellSample() const = 0;
};

}
