#include "../../socs/sa11xx/sa11xx_dma_capture.h"

#include "../../socs/sa11xx/sa11xx_dma_regs.h"
#include "../../socs/sa11xx/sa11xx_ssp_stream.h"
#include <cerfcore/boards/board_context.h>
#include "compaq_ipaq_h3000_family_id.h"
#include <cerfcore/core/cerf_emulator.h>

namespace cerfcore {

namespace {

class CompaqIpaqH3000AudioCapture : public Sa11xxDmaCapture {
public:
    using Sa11xxDmaCapture::Sa11xxDmaCapture;

    bool ShouldRegister() override {
        auto* bd = emu_.TryGet<BoardContext>();
        return bd && bd->GetBoardFamilyId() == BoardFamilyId::CompaqIpaqH3000;
    }

protected:
    Sa11xxAudioConfig AudioConfig() const override {
        return { sa11xx_dma::kDdarDevice, emu_.Get<Sa11xxSspStream>().DdarValue(true),
                 2, 16, 16384u, "CompaqIpaqH3000Capture" };
    }
};

}  /* namespace */

REGISTER_SERVICE(CompaqIpaqH3000AudioCapture);

}
