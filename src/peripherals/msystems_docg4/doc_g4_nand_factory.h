#pragma once

#include <cerfcore/core/service.h>

#include <cstdint>
#include <span>
#include <vector>

namespace cerfcore {

class DocG4NandFactory : public Service {
public:
    using Service::Service;
    virtual bool BuildImage(std::span<const uint8_t> storage, std::vector<uint8_t>& image) const = 0;
};

}
