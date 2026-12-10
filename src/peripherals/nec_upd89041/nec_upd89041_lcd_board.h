#pragma once

#include <cerfcore/core/service.h>

#include <cstdint>

namespace cerfcore {

class StateWriter;
class StateReader;

class NecUpd89041LcdBoard : public Service {
public:
    using Service::Service;

    virtual void DrivePanelSerial(uint16_t previous, uint16_t lines) = 0;

    virtual void SaveState(StateWriter& w)   = 0;
    virtual void RestoreState(StateReader& r) = 0;
};

}
