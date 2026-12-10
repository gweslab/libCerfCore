#include "../../peripherals/casio_companion_battery/casio_companion_battery_gauge.h"

#include "../nec_battery_adc_steps.h"
#include "casio_jx670_family_id.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>

namespace cerfcore {

namespace {

constexpr NecBatteryAdcStep kMainCell[] = {
    {3478u, 76}, {3313u, 51}, {3189u, 26}, {3064u, 11}, {2899u, 0},
};

constexpr uint16_t kBackupCellHealthy = 3478u;

class CasioJx670BatteryGauge : public CasioCompanionBatteryGauge {
public:
    using CasioCompanionBatteryGauge::CasioCompanionBatteryGauge;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJx670;
    }

    uint16_t MainCellSample(int charge_percent) const override { return NecBatteryAdcWord(kMainCell, charge_percent); }
    uint16_t BackupCellSample() const override { return kBackupCellHealthy; }
};

}

REGISTER_SERVICE_AS(CasioJx670BatteryGauge, CasioCompanionBatteryGauge);

}
