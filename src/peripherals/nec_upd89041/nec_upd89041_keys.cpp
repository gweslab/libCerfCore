#include "../../boards/casio_key_word.h"
#include "../casio_companion_keys/casio_companion_keys.h"
#include "nec_upd89041_kj_reset.h"
#include "nec_upd89041_source_unit.h"
#include <cerfcore/host/guest_deep_sleep.h>

namespace cerfcore {

namespace {

using cerf_nec_upd89041_detail::NecUpd89041SourceUnit;
using cerf_nec_upd89041_detail::UnitWidth;

class NecUpd89041Keys
    : public NecUpd89041SourceUnit<CasioCompanionKeys, CasioCompanionInterrupts::kSourceKeys, UnitWidth::kHalf> {
public:
    using NecUpd89041SourceUnit::NecUpd89041SourceUnit;

    void OnReady() override {
        unit_.Init(emu_.Get<CasioKeyWord>(), [this] { Changed(); });
        NecUpd89041SourceUnit::OnReady();
        emu_.Get<NecUpd89041KjReset>().RegisterListener([this] { unit_.ResetConfigBank(); });
        emu_.Get<GuestDeepSleep>().RegisterUserWakeInput([this] { unit_.LatchWake(CasioKeyWord::kPowerButton); });
    }

    uint8_t ReadByte(uint32_t addr) override {
        return static_cast<uint8_t>(ReadHalf(addr & ~1u) >> (8u * (addr & 1u)));
    }
};

}

REGISTER_SERVICE(NecUpd89041Keys);

}
