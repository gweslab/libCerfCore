#pragma once

#include "usb_host_transfers.h"
#include "../../execution/guest_cycle_clock.h"

#include <array>
#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

namespace cerfcore {

class CerfEmulator;
class DeferredJobs;
class StateReader;
class StateWriter;

struct UsbEnumeration {
    std::vector<uint8_t> device;
    std::vector<uint8_t> configuration;
    bool                 high_speed = false;
};

class UsbHostLinkClient {
public:
    virtual void LinkEnumerated(const UsbEnumeration& enumeration) = 0;
    virtual void LinkLost() = 0;
    virtual void TransferDone(const UsbTransfer& transfer, UsbTransferStatus status) = 0;

protected:
    ~UsbHostLinkClient() = default;
};

class UsbHostLink {
public:
    UsbHostLink(CerfEmulator& emu, UsbDevicePort& port, UsbHostLinkClient& client);

    void Attach();
    void Connect();
    void Disconnect(bool open);
    void                   Submit(UsbTransfer transfer);
    void                   ResetDevice();
    bool                   Unlink(uint32_t tag);
    void                   Resume();
    std::optional<uint8_t> EndpointType(uint32_t ep, bool in) const;

    void SaveState(StateWriter& w);
    void RestoreState(StateReader& r);

private:
    enum class Step : uint8_t {
        kIdle,
        kRecovery,
        kDevice,
        kAddress,
        kConfigHead,
        kConfigFull,
        kConfigure,
        kInterfaces,
        kReady,
        kAttach,
    };

    struct Done {
        UsbTransfer       transfer;
        UsbTransferStatus status;
    };

    void Run();
    void RunOnce();
    void BeginAttach();
    void StartReset();
    void BeginReset();
    void Lose();
    bool Enumerate();
    bool BuildStep();
    bool FinishStep();
    void Ready();
    void FailEnumeration(const char* what, UsbTransferStatus status);
    void RunPending();
    void Track(const UsbTransfer& transfer);

    CerfEmulator&           emu_;
    UsbDevicePort&          port_;
    UsbHostLinkClient&      client_;
    UsbHostTransfers        transfers_;
    DeferredJobs*           jobs_     = nullptr;
    GuestCycleClock*        clock_    = nullptr;
    GuestCycleClock::Event* attach_   = nullptr;
    GuestCycleClock::Event* recovery_ = nullptr;
    GuestCycleClock::Event* timeout_  = nullptr;
    GuestCycleClock::Event* idle_     = nullptr;
    bool                    running_  = false;
    bool                    rerun_    = false;

    bool                       connected_     = false;
    bool                       open_          = false;
    bool                       bus_idle_      = false;
    bool                       pulled_up_     = false;
    Step                       step_          = Step::kIdle;
    UsbTransfer                internal_;
    bool                       internal_open_ = false;
    uint32_t                   attempt_       = 0u;
    uint32_t                   interface_     = 0u;
    bool                       restoring_     = false;
    bool                       resetting_     = false;
    UsbTransfer                reset_;
    uint8_t                    configuration_ = 0u;
    std::array<uint8_t, 256>   alternates_{};
    UsbEnumeration             enumeration_;
    std::deque<UsbTransfer>    pending_;
    std::vector<Done>          done_;
};

}
