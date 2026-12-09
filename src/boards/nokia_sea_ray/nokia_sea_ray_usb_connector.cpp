#include "nokia_sea_ray_usb_connector.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/execution/jit_runner.h>
#include <cerfcore/host/machine_object_tree.h>
#include "../../peripherals/usb/usb_wall_charger.h"
#include "../../peripherals/usb/usbip_host.h"
#include "../../socs/msm8255/msm8255_usb_hs.h"
#include "nokia_sea_ray_family_id.h"

namespace cerfcore {

namespace {

constexpr char kObjectId[]   = "usb";
constexpr char kObjectName[] = "USB";

}

NokiaSeaRayUsbConnector::NokiaSeaRayUsbConnector(CerfEmulator& emu)
    : Service(emu),
      connector_(emu, ObjectIdentity{kObjectId, kObjectName},
                 [this]() -> UsbDevicePort& { return emu_.Get<Msm8255UsbHs>().DevicePort(); },
                 {UsbIpHost::Type(emu), UsbWallCharger::Type()}) {}

bool NokiaSeaRayUsbConnector::ShouldRegister() {
    return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::NokiaSeaRay;
}

void NokiaSeaRayUsbConnector::OnReady() {
    emu_.Get<MachineObjectTree>().Add(&connector_);
    emu_.Get<JitRunner>().RegisterPreStartHook([this] { connector_.Attach(); });
}

void NokiaSeaRayUsbConnector::OnShutdown() { connector_.OnShutdown(); }

void NokiaSeaRayUsbConnector::PlugCharger() { connector_.InsertHost(UsbWallCharger::kTypeId, std::string()); }

REGISTER_SERVICE(NokiaSeaRayUsbConnector);

}
