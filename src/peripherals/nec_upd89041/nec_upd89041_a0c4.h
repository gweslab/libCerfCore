#pragma once

#include "../casio_companion_a0c4/casio_companion_a0c4_registers.h"
#include "nec_upd89041_unit.h"

namespace cerfcore {

class NecUpd89041A0c4 : public cerf_nec_upd89041_detail::NecUpd89041Unit<CasioCompanionA0c4Registers> {
public:
    using NecUpd89041Unit::NecUpd89041Unit;

    bool BackupCellSelected() const { return unit_.BackupCellSelected(); }

    void SaveState(StateWriter& w) override;
    void RestoreState(StateReader& r) override;

protected:
    bool OnSignal(CasioCompanionA0c4Registers::Access result) override;
};

}
