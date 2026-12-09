#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/service.h>
#include <cerfcore/execution/jit_runner.h>
#include <cerfcore/host/machine_object_tree.h>
#include "../../boot/sec_flash.h"
#include "../../peripherals/usb/usb_connector.h"
#include "../../peripherals/usb/usbip_host.h"
#include "../../socs/imx51/imx51_usboh3.h"
#include "ford_sync_gen2_family_id.h"
#include "ford_sync_gen2_usb_flasher.h"

namespace cerfcore {

namespace {

constexpr char kObjectId[]   = "usb";
constexpr char kObjectName[] = "USB";

class FordSyncGen2UsbConnector : public Service {
public:
    explicit FordSyncGen2UsbConnector(CerfEmulator& emu)
        : Service(emu),
          connector_(emu, ObjectIdentity{kObjectId, kObjectName},
                     [this]() -> UsbDevicePort& { return emu_.Get<Imx51Usboh3>().DevicePort(); },
                     {FordSyncGen2UsbFlasher::Type(emu), UsbIpHost::Type(emu)}) {}

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::FordSyncGen2;
    }

    void OnReady() override {
        emu_.Get<MachineObjectTree>().Add(&connector_);
        const SecFlash* primary = emu_.TryGet<SecFlash>();
        if (primary && primary->IsPresent()) connector_.InsertHost(FordSyncGen2UsbFlasher::kTypeId, primary->Path());
        emu_.Get<JitRunner>().RegisterPreStartHook([this] { connector_.Attach(); });
    }

    void OnShutdown() override { connector_.OnShutdown(); }

private:
    UsbConnector connector_;
};

}

REGISTER_SERVICE(FordSyncGen2UsbConnector);

}
