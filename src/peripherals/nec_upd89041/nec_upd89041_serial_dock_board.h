#pragma once

#include <cerfcore/core/service.h>
#include <cerfcore/host/machine_object.h>

#include <cstdint>

namespace cerfcore {

class SerialEndpointPort;
class StateReader;
class StateWriter;

struct NecUpd89041SerialDock {
    ObjectIdentity port;
    uint32_t       carrier_pin = 0u;
};

class NecUpd89041SerialDockBoard : public Service {
public:
    using Service::Service;

    virtual NecUpd89041SerialDock ForSiu() const                             = 0;
    virtual void                  AttachSerialLine(SerialEndpointPort& port) = 0;
    virtual void                  SaveDock(StateWriter& w) const             = 0;
    virtual void                  RestoreDock(StateReader& r)                = 0;
};

}
