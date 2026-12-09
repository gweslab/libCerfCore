#pragma once

#include <cerfcore/core/service.h>

#include <cstdint>

namespace cerfcore {

class NecUpd89041StrapBoard : public Service {
public:
    using Service::Service;

    virtual uint32_t BoardId() const = 0;
    virtual uint32_t Straps() const  = 0;
};

}
