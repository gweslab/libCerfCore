#pragma once

#include "../casio_companion_comm_mode/casio_companion_comm_mode.h"
#include "nec_upd89041_source_unit.h"

namespace cerfcore {

class NecUpd89041CommMode
    : public cerf_nec_upd89041_detail::NecUpd89041SourceUnit<CasioCompanionCommMode, CasioCompanionInterrupts::kSourceCommMode,
                                                             cerf_nec_upd89041_detail::UnitWidth::kHalfAndWord> {
public:
    using NecUpd89041SourceUnit::NecUpd89041SourceUnit;

    void SetModemLevel(bool level);
    void SetDockSocket(uint32_t socket);
};

}
