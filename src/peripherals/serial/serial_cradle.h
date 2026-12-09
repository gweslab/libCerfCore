#pragma once

#include <cerfcore/host/machine_socket.h>
#include "../../host/host_side_failure.h"
#include "../targus_stowaway/stowaway_keyboard.h"
#include "serial_endpoint_port.h"

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace cerfcore {

class CerfEmulator;
class SerialEndpoint;
class StateWriter;
class StateReader;

class SerialCradle : public MachineSocket {
public:
    SerialCradle(CerfEmulator& emu, SerialEndpointPort& port, ObjectIdentity identity, SerialCradleMount mount);
    ~SerialCradle();

    void OnShutdown();

    void SaveCradleState(StateWriter& w);
    void RestoreCradleState(StateReader& r);

    std::string       ObjectId() const override { return identity_.id; }
    std::string       ObjectName() const override { return identity_.name; }
    MachineObjectKind ObjectKind() const override { return MachineObjectKind::kSerialPort; }

    std::optional<InsertedItem>  Inserted() const override;
    std::vector<InsertableType> Accepted() const override;
    void Eject() override;
    void EjectFrozen();

protected:
    void InsertAccepted(const std::string& type_id, const std::string& command_id,
                        const std::string& argument) override;

private:
    enum class Plugged { None, Modem, Link, Stowaway };

    static constexpr const char* kModemId    = "modem";
    static constexpr const char* kForwardId  = "forward";
    static constexpr const char* kStowawayId = "stowaway";

    void Replug(Plugged plugged, std::string link);
    void UnplugAt(uint64_t gen);
    void UnplugFrozen(std::optional<uint64_t> gen);
    void ReportFailure(uint64_t gen, const char* reason, uint32_t code);
    HostSideFailure SetPluggedLocked(Plugged plugged, std::string link, SerialPlugCause cause,
                                     std::unique_ptr<SerialEndpoint>& retired);
    void            UnseatLocked(SerialPlugCause cause, std::unique_ptr<SerialEndpoint>& retired);
    void            Reseat(Plugged before, Plugged after);
    void            Announce(Plugged before, Plugged after, HostSideFailure failure);

    CerfEmulator&       emu_;
    SerialEndpointPort& port_;
    ObjectIdentity      identity_;
    SerialCradleMount   mount_;

    std::mutex                      plug_mtx_;
    mutable std::mutex              mtx_;
    Plugged                         plugged_ = Plugged::None;
    std::string                     link_;
    SerialLinkFacts                 facts_;
    std::unique_ptr<SerialEndpoint> owned_;
    SerialEndpoint*                 endpoint_ = nullptr;
    StowawayKeyboard                keyboard_;
    uint64_t                        generation_ = 0;
    bool                            shut_down_  = false;
};

}
