#include "casio_jx530_battery.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/host/machine_object_tree.h>
#include "../../socs/vr41xx/vr41xx_giu.h"
#include "casio_jx530_family_id.h"

namespace cerfcore {

REGISTER_SERVICE(CasioJx530Battery);

namespace {

constexpr int kAcOfflineGpio     = 13;
constexpr int kAboveCriticalGpio = 5;
constexpr int kAboveCutoffGpio   = 4;
constexpr int kEmergencyGpio     = 6;
constexpr int kMainPowerGpio     = 8;
constexpr int kBackupLowGpio     = 7;

constexpr int kCriticalBelowPercent = 5;
constexpr int kEmptyBelowPercent    = 1;

constexpr ObjectRgb kChargeLit{80, 255, 80};

}

bool CasioJx530Battery::ShouldRegister() {
    return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJx530;
}

void CasioJx530Battery::OnReady() {
    auto& tree = emu_.Get<MachineObjectTree>();
    tree.Add(&battery_);
    tree.Add(&charge_led_);
    battery_.AddChangeListener([this] {
        DrivePowerPins();
        charge_led_.Refresh();
    });
    DrivePowerPins();
}

bool CasioJx530Battery::Powered() const {
    return battery_.OnExternalPower() || battery_.ChargePercent() >= kEmptyBelowPercent;
}

void CasioJx530Battery::DrivePowerPins() {
    auto&      giu     = emu_.Get<Vr41xxGiu>();
    const bool powered = Powered();
    giu.SetPinLevel(kAcOfflineGpio, !battery_.OnExternalPower());
    giu.SetPinLevel(kAboveCriticalGpio, battery_.ChargePercent() >= kCriticalBelowPercent);
    giu.SetPinLevel(kAboveCutoffGpio, powered);
    giu.SetPinLevel(kEmergencyGpio, !powered);
    giu.SetPinLevel(kMainPowerGpio, powered);
    giu.SetPinLevel(kBackupLowGpio, false);
}

LampState CasioJx530Battery::ChargeLed::Lamp() const { return LampState{battery_.Charging(), false, kChargeLit}; }

}
