#pragma once

#include <cerfcore/core/service.h>

#include <string>

namespace cerfcore {

class CasioJ740NandSeed : public Service {
public:
    using Service::Service;

    bool ShouldRegister() override;

    void Seed(const std::string& store_path);
};

}
