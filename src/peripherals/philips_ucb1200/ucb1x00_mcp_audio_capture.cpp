#include "../../socs/sa11xx/sa11xx_dma_capture.h"

#include "../../core/board_parts.h"
#include "../../socs/sa11xx/sa11xx_dma_regs.h"
#include "../../socs/sa11xx/sa11xx_mcp_audio_stream.h"
#include "../../socs/sa11xx/sa11xx_mcp_codec.h"
#include "ucb1x00_codec.h"

#include <cerfcore/core/cerf_emulator.h>

#include <cstddef>
#include <cstdint>

namespace cerfcore {

namespace {

class Ucb1x00McpAudioCapture : public Sa11xxDmaCapture {
public:
    using Sa11xxDmaCapture::Sa11xxDmaCapture;

    bool ShouldRegister() override {
        return emu_.TryGet<Sa11xxMcpCodec>() && emu_.Get<BoardParts>().Find("mic");
    }

protected:
    Sa11xxAudioConfig AudioConfig() const override {
        return { sa11xx_dma::kDdarDevice, emu_.Get<Sa11xxMcpAudioStream>().DdarValue(true),
                 1, 16, 0x2000u, "Ucb1x00McpAudioIn" };
    }

    void ConvertInput(int16_t* samples, size_t count) override {
        emu_.Get<Ucb1x00Codec>().InputSlots(Ucb1x00Codec::Path::Audio, samples, count, true);
    }
};

}

REGISTER_SERVICE(Ucb1x00McpAudioCapture);

}
