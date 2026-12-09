#pragma once

#include "nec_upd89041_pin_detector_bank.h"
#include "nec_upd89041_source_unit.h"

namespace cerfcore {

class NecUpd89041PinDetectors
    : public cerf_nec_upd89041_detail::NecUpd89041SourceUnit<NecUpd89041PinDetectorBank,
                                                             CasioCompanionInterrupts::kSourcePins,
                                                             cerf_nec_upd89041_detail::UnitWidth::kPerWidth> {
public:
    using NecUpd89041SourceUnit::NecUpd89041SourceUnit;

    void SetPinLevel(uint32_t pin, bool high);
    bool DockLevel() const { return unit_.DockLevel(); }
};

}
