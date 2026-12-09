#pragma once

#include "../casio_companion_audio/casio_companion_audio.h"
#include "nec_upd89041_source_unit.h"

namespace cerfcore {

class NecUpd89041Audio
    : public cerf_nec_upd89041_detail::NecUpd89041SourceUnit<CasioCompanionAudio, CasioCompanionInterrupts::kSourceAudio,
                                                             cerf_nec_upd89041_detail::UnitWidth::kPerWidth> {
public:
    explicit NecUpd89041Audio(CerfEmulator& emu) : NecUpd89041SourceUnit(emu, emu) {}

    void OnReady() override;
    void OnShutdown() override { unit_.Shutdown(); }
    void PostRestore() override;

    void SetRateDoubler(bool on) { unit_.SetRateDoubler(on); }
};

}
