#include "ucb1x00_codec.h"

#include "../../core/board_parts.h"
#include "philips_ucb1300_part_id.h"
#include <cerfcore/core/cerf_emulator.h>

#include <cstdint>

namespace cerfcore {

namespace {

/* Linux ucb1x00.h UCB_ID_1300 0x1005. NetBSD hpcmips ucb1200reg.h UCB1300_ID records
   0x100a for the same part. */
constexpr uint16_t kIdUcb1300 = 0x1005u;

/* UCB1300 datasheet p.50: TEL_DIV resets to 16, AUD_DIV to 9. */
constexpr uint16_t kResetTelDiv = 16u;
constexpr uint16_t kResetAudDiv = 9u;

constexpr uint16_t kAudioGainSteps = 31u;

class Ucb1300 : public Ucb1x00Codec {
public:
    using Ucb1x00Codec::Ucb1x00Codec;

    bool ShouldRegister() override {
        return emu_.Get<BoardParts>().Has(PartId::PhilipsUcb1300);
    }

protected:
    uint16_t DeviceId() const override { return kIdUcb1300; }

    std::array<uint16_t, 16> PowerOnRegs() const override {
        std::array<uint16_t, 16> r{};
        r[5] = kResetTelDiv;
        r[7] = kResetAudDiv;
        return r;
    }

    std::optional<AudioLevels> KnownAudioLevels() const override {
        return AudioLevels{kAudioGainSteps, true, true};
    }
};

}

REGISTER_SERVICE_AS(Ucb1300, Ucb1x00Codec);

}
