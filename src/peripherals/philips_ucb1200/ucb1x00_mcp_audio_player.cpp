#include "../../socs/sa11xx/sa11xx_dma_audio_player.h"

#include "../../socs/sa11xx/sa11xx_dma_regs.h"
#include "../../socs/sa11xx/sa11xx_mcp_audio_stream.h"
#include "../../socs/sa11xx/sa11xx_mcp_codec.h"
#include "ucb1x00_codec.h"

#include <cerfcore/core/cerf_emulator.h>

#include <cstddef>
#include <cstdint>

namespace cerfcore {

namespace {

class Ucb1x00McpAudioPlayer : public Sa11xxDmaAudioPlayer {
public:
    using Sa11xxDmaAudioPlayer::Sa11xxDmaAudioPlayer;

    bool ShouldRegister() override {
        return emu_.TryGet<Sa11xxMcpCodec>() != nullptr;
    }

protected:
    Sa11xxAudioConfig AudioConfig() const override {
        return { sa11xx_dma::kDdarDevice, emu_.Get<Sa11xxMcpAudioStream>().DdarValue(false),
                 1, 16, 0x2000u, "Ucb1x00McpAudio" };
    }

    bool ConvertOutput(int16_t* samples, size_t count) override {
        return emu_.Get<Ucb1x00Codec>().AudioOutput(samples, count);
    }
};

}

REGISTER_SERVICE(Ucb1x00McpAudioPlayer);

}
