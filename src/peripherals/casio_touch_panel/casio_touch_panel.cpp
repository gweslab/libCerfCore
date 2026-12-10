#include "../../socs/vr41xx/vr41xx_piu_panel.h"
#include "../../socs/vr41xx/vr41xx_piu_regs.h"

#include <cerfcore/core/cerf_emulator.h>
#include "../../boards/casio_jx530/casio_jx530_touch_part_id.h"
#include "../../boards/casio_tomcat/casio_tomcat_touch_part_id.h"
#include "../../core/board_parts.h"

#include <cstdint>
#include <optional>

namespace cerfcore {

namespace {

using cerf_vr41xx_piu_detail::kUndrivenPortSample;

class CasioTouchPanel : public Vr41xxPiuPanel {
public:
    using Vr41xxPiuPanel::Vr41xxPiuPanel;

    bool ShouldRegister() override {
        const BoardParts& parts = emu_.Get<BoardParts>();
        return parts.Has(PartId::CasioTomcatTouch) || parts.Has(PartId::CasioJx530Touch);
    }

    std::optional<uint16_t> PressureSample(bool) override { return std::nullopt; }

    uint16_t ReleasedPlateSample() override { return kUndrivenPortSample; }

    std::optional<uint16_t> PortSample(uint16_t) override { return kUndrivenPortSample; }
};

}

REGISTER_SERVICE_AS_ALSO(CasioTouchPanel, Vr41xxPiuScreen, Vr41xxPiuPanel);

}
