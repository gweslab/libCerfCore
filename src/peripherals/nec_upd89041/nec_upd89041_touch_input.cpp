#include "../../core/board_parts.h"
#include "nec_upd89041_analog_unit.h"
#include "nec_upd89041_part_id.h"
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/host/touch_input.h>

namespace cerfcore {

namespace {

class NecUpd89041TouchInput : public TouchInput {
public:
    using TouchInput::TouchInput;

    bool ShouldRegister() override { return emu_.Get<BoardParts>().Has(PartId::NecUpd89041); }

    void PenDown(int x, int y) override { emu_.Get<NecUpd89041AnalogUnit>().SetPen(true, x, y); }
    void PenMove(int x, int y) override { emu_.Get<NecUpd89041AnalogUnit>().SetPen(true, x, y); }
    void PenUp(int x, int y) override { emu_.Get<NecUpd89041AnalogUnit>().SetPen(false, x, y); }
    void CaptureLost() override { emu_.Get<NecUpd89041AnalogUnit>().CaptureLost(); }
};

}

REGISTER_SERVICE_AS(NecUpd89041TouchInput, TouchInput);

}
