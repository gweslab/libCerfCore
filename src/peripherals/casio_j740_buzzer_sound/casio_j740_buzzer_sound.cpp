#include <cerfcore/core/service.h>

#include "../../core/board_parts.h"
#include "../../host/guest_level_player.h"
#include "../nec_upd89041/nec_upd89041_blg.h"
#include "casio_j740_buzzer_sound_part_id.h"
#include <cerfcore/core/cerf_emulator.h>

#include <cstdint>

namespace cerfcore {

namespace {

constexpr GuestCycleClock::Rate kCountRate{NecUpd89041Blg::kCountClockHz, 1u};
constexpr int32_t               kAmplitude = 0x2000;

class CasioJ740BuzzerSound : public Service {
public:
    using Service::Service;

    bool ShouldRegister() override { return emu_.Get<BoardParts>().Has(PartId::CasioJ740BuzzerSound); }

    void OnReady() override {
        blg_ = &emu_.Get<NecUpd89041Blg>();
        player_.Start("CasioBuzzer", kCountRate, [this](GuestLevelOutput& out, uint64_t from, uint64_t to) {
            out.AddRectangle(0u, high_, period_, kAmplitude, from, to);
        });
        blg_->AddOutputListener([this] { Update(); });
        blg_->AddRestoreListener([this] { player_.EndStream(); });
    }

    void OnShutdown() override { player_.Stop(); }

private:
    void Update() {
        player_.Render();
        const CasioCompanionPwm::Output out = blg_->BuzzerOutput();
        period_                             = uint64_t{out.period} + 1u;
        high_                               = uint64_t{out.duty} + 1u;
        player_.SetAudible(out.enabled && high_ < period_);
    }

    NecUpd89041Blg*  blg_ = nullptr;
    GuestLevelPlayer player_{emu_};
    uint64_t         period_ = 1u;
    uint64_t         high_   = 0u;
};

}

REGISTER_SERVICE(CasioJ740BuzzerSound);

}
