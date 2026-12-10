#pragma once

#include <cerfcore/core/service.h>
#include <cerfcore/host/battery.h>

#include <cstdint>

namespace cerfcore {

class CasioCompanionBatteryGauge;

class CasioCompanionBattery : public Service {
public:
    using Service::Service;

    bool ShouldRegister() override;
    void OnReady() override;

    uint16_t CommandPortSample(uint32_t command, bool backup_cell_selected);

private:
    void DrivePowerPins();

    Battery                     battery_{emu_};
    CasioCompanionBatteryGauge* gauge_ = nullptr;
};

}
