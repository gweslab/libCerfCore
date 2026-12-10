#pragma once

#include "../casio_companion_block/casio_companion_block.h"

#include <cstdint>

namespace cerfcore {

class StateWriter;
class StateReader;

class CasioCompanionPwm : public CasioCompanionBlock<0x980u, 0x30u> {
public:
    enum class Channels : uint8_t { kTwo, kThree };

    struct Output {
        bool     enabled = false;
        uint32_t period  = 0u;
        uint32_t duty    = 0u;
    };

    explicit CasioCompanionPwm(Channels channels = Channels::kTwo) : channels_(channels) {}

    void   PowerOn();
    Access Read(uint32_t companion_off, uint32_t& out) const;
    Access Write(uint32_t companion_off, uint32_t value);

    bool   ChannelEnabled(uint32_t channel) const { return enable_[channel] != 0u; }
    Output Channel2() const { return Output{enable2_ != 0u, period2_, duty2_}; }

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

private:
    static constexpr uint32_t kBaseChannels = 2u;

    template <class Self>
    static auto* FieldOf(Self& self, uint32_t bank_off);
    static bool  Readable(uint32_t bank_off);
    bool         ConfigAccepted(uint32_t value) const;

    Channels channels_;
    uint32_t enable_[kBaseChannels] = {};
    uint32_t period_[kBaseChannels] = {};
    uint32_t duty_[kBaseChannels]   = {};
    uint32_t config_                = 0;
    uint32_t enable2_               = 0;
    uint32_t period2_               = 0;
    uint32_t duty2_                 = 0;
};

}
