#include "../../peripherals/casio_companion_battery/casio_companion_battery_gauge.h"

#include "../../socs/vr41xx/vr41xx_piu_regs.h"
#include "../nec_battery_adc_steps.h"
#include "casio_j740_family_id.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>

namespace cerfcore {

namespace {

constexpr NecBatteryAdcStep kMainCell[] = {
    {3478u, 76}, {3313u, 51}, {3147u, 26}, {3064u, 11}, {3023u, 0},
};

class CasioJ740BatteryGauge : public CasioCompanionBatteryGauge {
public:
    using CasioCompanionBatteryGauge::CasioCompanionBatteryGauge;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJ740;
    }

    uint16_t MainCellSample(int charge_percent) const override { return NecBatteryAdcWord(kMainCell, charge_percent); }
    uint16_t BackupCellSample() const override { return cerf_vr41xx_piu_detail::kUndrivenPortSample; }
};

}

REGISTER_SERVICE_AS(CasioJ740BatteryGauge, CasioCompanionBatteryGauge);

}
