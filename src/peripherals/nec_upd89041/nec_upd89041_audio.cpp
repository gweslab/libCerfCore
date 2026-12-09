#include "nec_upd89041_audio.h"

namespace cerfcore {

REGISTER_SERVICE(NecUpd89041Audio);

void NecUpd89041Audio::OnReady() {
    unit_.Init(emu_, [this] { Changed(); });
    NecUpd89041SourceUnit::OnReady();
}

void NecUpd89041Audio::PostRestore() {
    unit_.PostRestore();
    NecUpd89041SourceUnit::PostRestore();
}

}
