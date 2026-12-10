#include "../../peripherals/nec_upd89041/nec_upd89041_analog_unit.h"
#include "casio_j740_family_id.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/host/device_buttons.h>

#include <cstdint>
#include <vector>

namespace cerfcore {

namespace {

class CasioJ740DeviceButtons : public DeviceButtons {
public:
    using DeviceButtons::DeviceButtons;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJ740;
    }

    std::vector<ButtonSpec> BoardButtons() override {
        static constexpr uint16_t        kBezelPanelY = 352;
        static constexpr DeviceTouchZone kBezel[]     = {
            { "calendar", "Calendar", 17,  kBezelPanelY },
            { "contacts", "Contacts", 51,  kBezelPanelY },
            { "tasks",    "Tasks",    85,  kBezelPanelY },
            { "notes",    "Notes",    120, kBezelPanelY },
            { "inbox",    "Inbox",    154, kBezelPanelY },
            { "internet", "Internet", 188, kBezelPanelY },
            { "settings", "Settings", 222, kBezelPanelY },
        };
        return TouchZoneButtons(
            kBezel, [this](uint16_t x, uint16_t y) { emu_.Get<NecUpd89041AnalogUnit>().PressPanelZone(x, y); },
            [this](uint16_t, uint16_t) { emu_.Get<NecUpd89041AnalogUnit>().ReleasePanelZone(); });
    }
};

}

REGISTER_SERVICE_AS(CasioJ740DeviceButtons, DeviceButtons);

}
