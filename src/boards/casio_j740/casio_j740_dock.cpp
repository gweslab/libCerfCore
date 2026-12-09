#include "../../peripherals/casio_companion_comm_mode/casio_companion_comm_mode.h"
#include "../../peripherals/nec_upd89041/nec_upd89041_comm_mode.h"
#include "../../peripherals/nec_upd89041/nec_upd89041_serial_dock_board.h"
#include "../../peripherals/nec_upd89041/nec_upd89041_usb_control.h"
#include "../../peripherals/serial/serial_cradle.h"
#include "../../peripherals/serial/serial_endpoint_port.h"
#include "../../peripherals/targus_stowaway/stowaway_keyboard.h"
#include "../../peripherals/usb/usb_connector.h"
#include "../../peripherals/usb/usbip_host.h"
#include "casio_j740_family_id.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/execution/jit_runner.h>
#include <cerfcore/host/machine_object_tree.h>
#include <cerfcore/host/machine_socket.h>
#include <cerfcore/state/emulation_freeze.h>
#include <cerfcore/state/state_stream.h>

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace cerfcore {

namespace {

constexpr char     kDockId[]         = "dock";
constexpr char     kDockName[]       = "Dock connector";
constexpr char     kSerialPortId[]   = "serial_port";
constexpr char     kSerialPortName[] = "COM1";
constexpr char     kUsbPortId[]      = "usb";
constexpr char     kUsbPortName[]    = "USB";
constexpr char     kSerialDockId[]   = "serial_dock";
constexpr char     kSerialDockName[] = "Serial dock";
constexpr char     kUsbCradleId[]    = "usb_cradle";
constexpr char     kUsbCradleName[]  = "USB cradle";
constexpr char     kStowawayId[]     = "stowaway";
constexpr char     kStowawayName[]   = "Stowaway Keyboard";
constexpr char     kInsert[]         = "insert";
constexpr uint32_t kSerialDockSocket = 0x08u;
constexpr uint32_t kUsbCradleSocket  = 0x0Cu;
constexpr uint32_t kDockCarrierPin   = 4u;

enum class Dock : uint8_t { kNone, kSerial, kUsb, kStowaway };

uint32_t DockSocket(Dock dock) {
    switch (dock) {
        case Dock::kSerial:   return kSerialDockSocket;
        case Dock::kStowaway: return kSerialDockSocket;
        case Dock::kUsb:      return kUsbCradleSocket;
        case Dock::kNone:     break;
    }
    return CasioCompanionCommMode::kNoDockSocket;
}

class CasioJ740Dock : public NecUpd89041SerialDockBoard, public MachineSocket {
public:
    explicit CasioJ740Dock(CerfEmulator& emu)
        : NecUpd89041SerialDockBoard(emu),
          usb_(emu, ObjectIdentity{kUsbPortId, kUsbPortName},
               [this]() -> UsbDevicePort& { return emu_.Get<NecUpd89041UsbControl>().DevicePort(); },
               {UsbIpHost::Type(emu)}),
          keyboard_(emu) {}

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJ740;
    }

    void OnReady() override {
        comm_ = &emu_.Get<NecUpd89041CommMode>();
        emu_.Get<MachineObjectTree>().Add(this);
        emu_.Get<JitRunner>().RegisterPreStartHook([this] { usb_.Attach(); });
    }

    void OnShutdown() override {
        usb_.OnShutdown();
        bool leaving = false;
        {
            std::lock_guard<std::mutex> lk(mtx_);
            shut_down_ = true;
            leaving    = dock_ == Dock::kStowaway;
            if (leaving) keyboard_.Unplug(*line_, SerialPlugCause::kLive);
        }
        if (leaving) emu_.Get<MachineObjectTree>().Remove(&keyboard_);
    }

    std::string       ObjectId() const override { return kDockId; }
    std::string       ObjectName() const override { return kDockName; }
    MachineObjectKind ObjectKind() const override { return MachineObjectKind::kDockConnector; }

    NecUpd89041SerialDock ForSiu() const override {
        return {.port = {kSerialPortId, kSerialPortName}, .carrier_pin = kDockCarrierPin};
    }

    void AttachSerialLine(SerialEndpointPort& port) override {
        line_   = &port;
        serial_ = port.Cradle();
    }

    std::optional<InsertedItem> Inserted() const override {
        switch (Current()) {
            case Dock::kSerial:   return InsertedItem{kSerialDockId, kSerialDockName, NoCardFacts{}};
            case Dock::kUsb:      return InsertedItem{kUsbCradleId, kUsbCradleName, NoCardFacts{}};
            case Dock::kStowaway: return InsertedItem{kStowawayId, kStowawayName, NoCardFacts{}};
            case Dock::kNone:     break;
        }
        return std::nullopt;
    }

    std::vector<InsertableType> Accepted() const override {
        return {InsertableType{kSerialDockId, kSerialDockName, {InsertCommand{kInsert, {}}}},
                InsertableType{kUsbCradleId, kUsbCradleName, {InsertCommand{kInsert, {}}}},
                InsertableType{kStowawayId, kStowawayName, {InsertCommand{kInsert, {}}}}};
    }

    void Eject() override { Replug(Dock::kNone); }

    void SaveDock(StateWriter& w) const override { w.Write<uint8_t>("dock_kind", static_cast<uint8_t>(Current())); }

    void RestoreDock(StateReader& r) override {
        uint8_t kind = 0u;
        r.Read("dock_kind", kind);
        const Dock next = static_cast<Dock>(kind);
        if (const std::optional<Dock> before = ChangeFrozen(next, SerialPlugCause::kRestore))
            Announce(*before, next);
    }

protected:
    void InsertAccepted(const std::string& type_id, const std::string&, const std::string&) override {
        if (type_id == kSerialDockId) Replug(Dock::kSerial);
        if (type_id == kUsbCradleId) Replug(Dock::kUsb);
        if (type_id == kStowawayId) Replug(Dock::kStowaway);
    }

private:
    Dock Current() const {
        std::lock_guard<std::mutex> lk(mtx_);
        return dock_;
    }

    MachineObject* Child(Dock dock) {
        if (dock == Dock::kSerial) return serial_;
        if (dock == Dock::kUsb) return &usb_;
        if (dock == Dock::kStowaway) return &keyboard_;
        return nullptr;
    }

    void LeaveChild(Dock dock, SerialPlugCause cause) {
        MachineObject* child = Child(dock);
        if (!child) return;
        if (dock == Dock::kUsb) usb_.EjectFrozen();
        if (dock == Dock::kSerial && cause == SerialPlugCause::kLive) serial_->EjectFrozen();
        emu_.Get<MachineObjectTree>().Remove(child);
    }

    void AddChild(Dock dock) {
        if (MachineObject* child = Child(dock)) emu_.Get<MachineObjectTree>().Add(child, this);
    }

    void Announce(Dock before, Dock after) {
        if (before != Dock::kNone) ReportEjected();
        if (after != Dock::kNone) ReportInserted();
    }

    void Replug(Dock next) {
        std::optional<Dock> before;
        {
            auto                        frozen = emu_.Get<EmulationFreeze>().WorkerSection();
            std::lock_guard<std::mutex> replug(replug_mtx_);
            before = ChangeFrozen(next, SerialPlugCause::kLive);
        }
        if (before) Announce(*before, next);
    }

    std::optional<Dock> ChangeFrozen(Dock next, SerialPlugCause cause) {
        Dock before = Dock::kNone;
        {
            std::lock_guard<std::mutex> lk(mtx_);
            if (shut_down_ || dock_ == next) return std::nullopt;
            before = dock_;
            if (before == Dock::kStowaway) keyboard_.Unplug(*line_, cause);
            if (next == Dock::kStowaway) keyboard_.Plug(*line_, cause);
            dock_ = next;
            if (cause == SerialPlugCause::kLive) comm_->SetDockSocket(DockSocket(next));
        }
        LeaveChild(before, cause);
        AddChild(next);
        return before;
    }

    UsbConnector         usb_;
    StowawayKeyboard     keyboard_;
    SerialEndpointPort*  line_   = nullptr;
    SerialCradle*        serial_ = nullptr;
    NecUpd89041CommMode* comm_   = nullptr;
    std::mutex           replug_mtx_;
    mutable std::mutex   mtx_;
    Dock                 dock_      = Dock::kNone;
    bool                 shut_down_ = false;
};

}

REGISTER_SERVICE_AS(CasioJ740Dock, NecUpd89041SerialDockBoard);

}
