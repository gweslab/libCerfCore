#pragma once

#include <cerfcore/core/service.h>

namespace cerfcore {

class StateWriter;
class StateReader;

class NecUpd89041I2cBoard : public Service {
public:
    using Service::Service;

    virtual void OnLines(bool scl, bool sda_out) = 0;
    virtual bool SdaReleased() const = 0;

    virtual void SaveState(StateWriter& w)   = 0;
    virtual void RestoreState(StateReader& r) = 0;
};

}
