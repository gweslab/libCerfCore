#pragma once

#include "service.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace cerfcore {

struct DbGaColorScheme {
    std::string           id;
    std::string           name;
    std::vector<uint32_t> colors;
};

class GaColorSchemeDatabase : public Service {
public:
    using Service::Service;

    void OnReady() override;

    std::span<const DbGaColorScheme> Schemes() const { return schemes_; }

private:
    std::vector<DbGaColorScheme> schemes_;
};

}
