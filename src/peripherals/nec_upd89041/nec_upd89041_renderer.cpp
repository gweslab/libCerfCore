#include "../../host/panel_frame_renderer.h"

#include "../../core/board_parts.h"
#include "../../lcd/panel_scanout.h"
#include "nec_upd89041_lcd.h"
#include "nec_upd89041_part_id.h"
#include <cerfcore/core/board_database.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/device_config.h>

#include <cstdint>

namespace cerfcore {

namespace {

class NecUpd89041Renderer : public PanelFrameRenderer {
public:
    using PanelFrameRenderer::PanelFrameRenderer;

    bool ShouldRegister() override { return emu_.Get<BoardParts>().Has(PartId::NecUpd89041); }

    void OnReady() override {
        lcd_   = &emu_.Get<NecUpd89041Lcd>();
        panel_ = *emu_.Get<BoardDatabase>().FindBoard(emu_.Get<DeviceConfig>().board_id)->lcd_panel_size;
    }

    void PresentedSize(uint32_t& w, uint32_t& h) override {
        w = panel_.width;
        h = panel_.height;
    }

    bool HasFrame() override { return lcd_->PanelOn(); }

    void RenderInto(uint32_t* dib, uint32_t host_w, uint32_t host_h) override {
        const PanelSurface src{.fb     = lcd_->Frame(),
                               .stride = NecUpd89041Lcd::kFrameStrideBytes,
                               .width  = panel_.width,
                               .height = panel_.height};
        scanout_.Blit(src, dib, host_w, host_h);
    }

private:
    NecUpd89041Lcd* lcd_ = nullptr;
    DbLcdPanelSize  panel_{};
    PanelScanout    scanout_{PanelPixelFormat::kRgb565Le};
};

}

REGISTER_SERVICE_AS(NecUpd89041Renderer, PanelFrameRenderer);

}
