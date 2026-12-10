#define NOMINMAX

#include "casio_jx530_asic.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include "../../host/panel_frame_renderer.h"
#include "../../lcd/panel_scanout.h"
#include "casio_jx530_family_id.h"

namespace cerfcore {

namespace {

class CasioJx530Renderer : public PanelFrameRenderer {
public:
    using PanelFrameRenderer::PanelFrameRenderer;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJx530;
    }

    void PresentedSize(uint32_t& w, uint32_t& h) override {
        w = CasioJx530Asic::kVisibleW;
        h = CasioJx530Asic::kVisibleH;
    }

    bool HasFrame() override { return emu_.Get<CasioJx530Asic>().IsDisplayEnabled(); }

    void RenderInto(uint32_t* dib, uint32_t host_w, uint32_t host_h) override {
        const PanelSurface src{.fb     = emu_.Get<CasioJx530Asic>().FbBytes(),
                               .stride = CasioJx530Asic::kPitchBytes,
                               .width  = CasioJx530Asic::kVisibleW,
                               .height = CasioJx530Asic::kVisibleH};
        scanout_.Blit(src, dib, host_w, host_h);
    }

private:
    PanelScanout scanout_{PanelPixelFormat::kRgb565Le};
};

}

REGISTER_SERVICE_AS(CasioJx530Renderer, PanelFrameRenderer);

}
