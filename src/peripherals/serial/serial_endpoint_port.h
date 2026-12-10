#pragma once

#include "serial_line.h"
#include "serial_line_timer.h"

#include <cerfcore/host/machine_object.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>

namespace cerfcore {

class CerfEmulator;
class SerialCradle;
class SerialEndpoint;
class StateWriter;
class StateReader;

struct SerialControlLines {
    bool dtr      = false;
    bool rts      = false;
    bool in_break = false;
};

enum class SerialPlugCause { kLive, kRestore };

enum class SerialCradleMount { kMachine, kCableEnd };

class SerialEndpointPort {
public:
    using ControlFn = std::function<SerialControlLines()>;

    SerialEndpointPort(SerialLine& line, SerialLineTimer& timer, ControlFn control);
    ~SerialEndpointPort();

    void AttachCradle(CerfEmulator& emu, ObjectIdentity identity,
                      SerialCradleMount mount = SerialCradleMount::kMachine);
    void SetActivityObject(MachineObject* object) { activity_ = object; }
    SerialCradle* Cradle() const;
    void          OnShutdown();

    void Connect(SerialEndpoint& ep, SerialPlugCause cause);
    void Disconnect(SerialEndpoint& ep, SerialPlugCause cause);

    void SetEndpoint(SerialEndpoint* ep);
    void NotifyControlLines();
    void ResendModemInputs();
    bool DeliverTx(const uint8_t* data, size_t n, bool wire_connected);
    void MarkTx();
    void MarkRx();

    void SetRxDrainCallback(SerialLine::RxDrainFn cb);
    void NotifyRxDrained();
    void SetLineConfigCallback(SerialLine::LineConfigFn cb);
    void NotifyLineConfig(const SerialLine::LineConfig& cfg);

    void ArmTimer(int64_t delay_ns);
    void DisarmTimer();
    void OnTimer();

    void SaveCradleState(StateWriter& w);
    void RestoreCradleState(StateReader& r);
    void SaveEndpointState(StateWriter& w) const;
    void RestoreEndpointState(StateReader& r);
    void PostRestore();

private:
    SerialLine&      line_;
    SerialLineTimer& timer_;
    ControlFn        control_;
    MachineObject*   activity_ = nullptr;

    mutable std::recursive_mutex mu_;
    SerialEndpoint*              endpoint_ = nullptr;
    SerialLine::RxDrainFn        rx_drain_;
    SerialLine::LineConfigFn     line_cfg_cb_;
    bool                         lines_known_ = false;
    bool                         lines_held_  = false;
    bool                         sent_dtr_    = false;
    bool                         sent_rts_    = false;
    bool                         sent_break_  = false;

    std::unique_ptr<SerialCradle> cradle_;
};

}
