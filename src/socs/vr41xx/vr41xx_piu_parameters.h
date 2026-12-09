#pragma once

#include <cstdint>
#include <optional>

namespace cerfcore {

class StateWriter;
class StateReader;

namespace cerf_vr41xx_piu_detail {

class Vr41xxPiuParameters {
public:
    explicit Vr41xxPiuParameters(uint16_t sivl_power_on);

    std::optional<uint16_t> Read(uint32_t offset) const;
    bool                    Write(uint32_t offset, uint16_t value);
    void                    Reset();
    void                    ClearAdPortScanStart();

    uint16_t Sivl() const { return sivl_; }
    uint16_t Stbl() const { return stbl_; }
    uint16_t Cmd() const { return cmd_; }
    uint16_t Ascn() const { return ascn_; }
    uint16_t Amsk() const { return amsk_; }

    void Save(StateWriter& w) const;
    void Restore(StateReader& r);

private:
    uint16_t sivl_power_on_ = 0;
    uint16_t sivl_          = 0;
    uint16_t stbl_          = 0;
    uint16_t cmd_           = 0;
    uint16_t ascn_          = 0;
    uint16_t amsk_          = 0;
};

}

}
