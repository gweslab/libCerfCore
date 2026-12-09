#pragma once

#include <cerfcore/core/service.h>

namespace cerfcore {

class ResetSwitch : public Service {
public:
    using Service::Service;

    virtual void Press() = 0;
};

}
