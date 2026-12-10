#include "../../socs/sa11xx/sa11xx_dma_audio_player.h"

#include "../../socs/sa11xx/sa11xx_dma_regs.h"
#include "../../socs/sa11xx/sa11xx_ssp_stream.h"
#include <cerfcore/boards/board_context.h>
#include "pangolin_family_id.h"
#include <cerfcore/core/cerf_emulator.h>

namespace cerfcore {

namespace {

class PangolinAudioPlayer : public Sa11xxDmaAudioPlayer {
public:
    using Sa11xxDmaAudioPlayer::Sa11xxDmaAudioPlayer;

    bool ShouldRegister() override {
        auto* bd = emu_.TryGet<BoardContext>();
        return bd && bd->GetBoardFamilyId() == BoardFamilyId::Pangolin;
    }

protected:
    Sa11xxAudioConfig AudioConfig() const override {
        return { sa11xx_dma::kDdarDevice, emu_.Get<Sa11xxSspStream>().DdarValue(false),
                 2, 16, 0x2000u, "SmartBookAudio" };
    }
};

}  /* namespace */

REGISTER_SERVICE(PangolinAudioPlayer);

}
