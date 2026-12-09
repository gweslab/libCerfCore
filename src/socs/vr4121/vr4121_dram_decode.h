#pragma once

#include <cerfcore/core/service.h>
#include "../vr41xx/vr41xx_dram_chips.h"

#include <cstdint>
#include <string>
#include <vector>

namespace cerfcore {

class Vr4121DramDecode : public Service {
public:
    using Service::Service;

    bool ShouldRegister() override;

    void Begin(uint16_t cnt1, uint16_t cnt3, uint16_t ramsize);
    void Check(uint16_t cnt1, uint16_t cnt3, uint16_t ramsize) const;
    std::string Mismatch(uint16_t cnt1, uint16_t cnt3, uint16_t ramsize) const;
    bool        ExpansionChipFitted() const;
    uint32_t    ExpansionBase() const;
    uint32_t    ExpansionEnd() const;
    void        ApplyExpansionAccess(uint16_t cnt3) const;

private:
    using Chip = Vr41xxDramChips::Chip;

    std::vector<Chip> ExpansionChips() const;
    static uint64_t Signature(uint16_t cnt1, uint16_t cnt3, uint16_t ramsize);
    uint32_t SizeCodeBytes(bool dbus32, uint32_t code) const;
    uint32_t BankCapacity(bool dbus32, uint32_t bank, uint16_t cnt1, uint16_t cnt3,
                          uint16_t ramsize, std::string& why) const;

    uint64_t signature_ = 0;
};

}
