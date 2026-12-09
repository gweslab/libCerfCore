#pragma once

#include <cerfcore/core/service.h>

#include <functional>

namespace cerfcore {

class NecUpd89041UsbBoard : public Service {
public:
    using Service::Service;

    virtual bool PullUp() const                              = 0;
    virtual void AddPullUpListener(std::function<void()> fn) = 0;
};

}
