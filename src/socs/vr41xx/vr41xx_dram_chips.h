#pragma once

#include <cerfcore/core/service.h>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace cerfcore {

class Vr41xxDramChips : public Service {
public:
    struct Chip {
        uint32_t bank  = 0;
        uint32_t base  = 0;
        uint32_t bytes = 0;
    };

    struct BankDecode {
        std::function<bool(uint32_t bank)>                       checked;
        std::function<uint32_t(uint32_t bank, std::string& why)> span;
        bool                                                     span_mirrors_chip = false;
    };

    using Service::Service;

    bool ShouldRegister() override;
    void OnReady() override;

    const std::vector<Chip>& Chips() const { return chips_; }

    std::string Mismatch(const BankDecode& decode) const;

private:
    std::vector<Chip> chips_;
};

}
