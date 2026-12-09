#pragma once

#include <cerfcore/core/callback_list.h>
#include <cerfcore/host/machine_socket.h>
#include "../socket_replug_gap.h"
#include "usb_host.h"
#include "usb_host_link.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace cerfcore {

class CerfEmulator;
class StateReader;
class StateWriter;

class UsbConnector : public MachineSocket, private UsbHostLinkClient {
public:
    using DevicePort = std::function<UsbDevicePort&()>;

    UsbConnector(CerfEmulator& emu, ObjectIdentity identity, DevicePort device, std::vector<UsbHostType> types);

    void     Attach();
    void     OnShutdown();
    void     InsertHost(const std::string& type_id, const std::string& answer);
    UsbCable Cable() const;
    void     AddChangeListener(std::function<void()> fn);

    std::string       ObjectId() const override { return identity_.id; }
    std::string       ObjectName() const override { return identity_.name; }
    MachineObjectKind ObjectKind() const override { return MachineObjectKind::kUsbPort; }

    std::optional<InsertedItem>  Inserted() const override;
    std::vector<InsertableType> Accepted() const override;
    void                        Eject() override;
    void                        EjectFrozen();

    void SaveObjectState(StateWriter& w) const override;
    void RestoreObjectState(StateReader& r) override;

protected:
    void InsertAccepted(const std::string& type_id, const std::string& command_id,
                        const std::string& argument) override;

private:
    void LinkEnumerated(const UsbEnumeration& enumeration) override;
    void LinkLost() override;
    void TransferDone(const UsbTransfer& transfer, UsbTransferStatus status) override;

    UsbHostLink&             Link();
    const UsbHostType*       FindType(const std::string& type_id) const;
    std::shared_ptr<UsbHost> Host() const;
    std::shared_ptr<UsbHost> LinkHost() const;
    UsbHost::Lost            LostFor(const std::shared_ptr<UsbHost>& host);
    bool                     CloseHost();
    void                     Plug(const UsbHostType& type, const std::string& text);
    void                     SetHost(std::shared_ptr<UsbHost> host);
    UsbCable                 TargetLocked() const;
    bool                     PresentLocked(bool replug = false);
    void                     GapClosed();
    void                     CableChanged();
    void                     ApplyCable();

    CerfEmulator&                emu_;
    ObjectIdentity               identity_;
    DevicePort                   device_;
    std::vector<UsbHostType>     types_;
    std::once_flag               link_once_;
    std::unique_ptr<UsbHostLink> link_;
    mutable std::mutex           mtx_;
    std::shared_ptr<UsbHost>     host_;
    std::shared_ptr<UsbHost>     link_host_;
    bool                         resume_link_ = false;
    UsbCable                     cable_       = UsbCable::kNone;
    SocketReplugGap              gap_;
    CallbackList<>               listeners_;
};

}
