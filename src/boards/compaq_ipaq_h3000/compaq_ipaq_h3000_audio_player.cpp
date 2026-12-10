#include "../../socs/sa11xx/sa11xx_dma_audio_player.h"

#include "../../socs/sa11xx/sa11xx_dma_regs.h"
#include "../../socs/sa11xx/sa11xx_ssp_stream.h"
#include <cerfcore/boards/board_context.h>
#include "compaq_ipaq_h3000_family_id.h"
#include <cerfcore/core/cerf_emulator.h>
#include "compaq_ipaq_h3000_audio_amp.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace cerfcore {

namespace {

class CompaqIpaqH3000AudioPlayer : public Sa11xxDmaAudioPlayer {
public:
    using Sa11xxDmaAudioPlayer::Sa11xxDmaAudioPlayer;

    bool ShouldRegister() override {
        auto* bd = emu_.TryGet<BoardContext>();
        return bd && bd->GetBoardFamilyId() == BoardFamilyId::CompaqIpaqH3000;
    }

protected:
    Sa11xxAudioConfig AudioConfig() const override {
        return { sa11xx_dma::kDdarDevice, emu_.Get<Sa11xxSspStream>().DdarValue(false),
                 2, 16, 16384u, "CompaqIpaqH3000Audio" };
    }

    bool ConvertOutput(int16_t* samples, size_t count) override {
        if (emu_.Get<CompaqIpaqH3000AudioAmp>().Powered()) return true;
        std::fill_n(samples, count, int16_t{0});
        return false;
    }
};

}  /* namespace */

REGISTER_SERVICE(CompaqIpaqH3000AudioPlayer);

}
