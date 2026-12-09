#include "casio_companion_battery.h"

#include "../../boards/casio_j740/casio_j740_family_id.h"
#include "../../boards/casio_jx670/casio_jx670_family_id.h"
#include "../../socs/vr41xx/vr41xx_giu.h"
#include "../../socs/vr41xx/vr41xx_piu_regs.h"
#include "casio_companion_battery_gauge.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/host/machine_object_tree.h>

namespace cerfcore {

REGISTER_SERVICE(CasioCompanionBattery);

namespace {

constexpr int      kOnBatteryGpio      = 12;
constexpr int      kChargingGpio       = 2;
constexpr uint32_t kBatteryPortCommand = 5u;

}

bool CasioCompanionBattery::ShouldRegister() {
    const auto family = emu_.Get<BoardContext>().GetBoardFamilyId();
    return family == BoardFamilyId::CasioJ740 || family == BoardFamilyId::CasioJx670;
}

void CasioCompanionBattery::OnReady() {
    gauge_ = &emu_.Get<CasioCompanionBatteryGauge>();
    emu_.Get<MachineObjectTree>().Add(&battery_);
    battery_.AddChangeListener([this] { DrivePowerPins(); });
    DrivePowerPins();
}

uint16_t CasioCompanionBattery::CommandPortSample(uint32_t command, bool backup_cell_selected) {
    if (command != kBatteryPortCommand) return cerf_vr41xx_piu_detail::kUndrivenPortSample;
    return backup_cell_selected ? gauge_->BackupCellSample() : gauge_->MainCellSample(battery_.ChargePercent());
}

void CasioCompanionBattery::DrivePowerPins() {
    auto& giu = emu_.Get<Vr41xxGiu>();
    giu.SetPinLevel(kOnBatteryGpio, battery_.OnBattery());
    giu.SetPinLevel(kChargingGpio, battery_.Charging());
}

}
