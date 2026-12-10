#include "nec_upd89041_i2c_board.h"
#include "nec_upd89041_window.h"

namespace cerfcore {

namespace {

using namespace cerf_nec_upd89041_detail;

constexpr uint32_t kOffEnable = 0x00u;
constexpr uint32_t kOffA194   = 0x54u;
constexpr uint32_t kOffScl    = 0x5Cu;
constexpr uint32_t kOffSdaOut = 0x60u;
constexpr uint32_t kOffSdaIn  = 0x64u;
constexpr uint16_t kLineBit   = 0x1u;

constexpr RegWindowModel I2cLinesModel() {
    RegWindowModel m = WordWindow(0x0A00A140u, 0x68u);
    SetGuardedWord(m, kOffEnable, {.settable = kLineBit});
    SetGuardedWord(m, kOffA194, {});
    SetGuardedWord(m, kOffScl, {.power_on = kLineBit, .settable = kLineBit});
    SetGuardedWord(m, kOffSdaOut, {.power_on = kLineBit, .settable = kLineBit});
    SetWord(m, kOffSdaIn, ReadKind::kSampled, WriteKind::kFatal);
    return m;
}

constexpr RegWindowModel kI2cLinesModel = I2cLinesModel();

class NecUpd89041I2cLines : public NecUpd89041Window<kI2cLinesModel> {
public:
    using NecUpd89041Window::NecUpd89041Window;

    void OnReady() override {
        NecUpd89041Window::OnReady();
        board_ = &emu_.Get<NecUpd89041I2cBoard>();
    }

    void SaveState(StateWriter& w) override {
        NecUpd89041Window::SaveState(w);
        board_->SaveState(w);
    }

    void RestoreState(StateReader& r) override {
        NecUpd89041Window::RestoreState(r);
        board_->RestoreState(r);
    }

protected:
    void AfterStore(uint32_t i) override {
        if (i != kOffScl / 2u && i != kOffSdaOut / 2u) return;
        board_->OnLines((StoredReg(kOffScl / 2u) & kLineBit) != 0u, (StoredReg(kOffSdaOut / 2u) & kLineBit) != 0u);
    }

    uint16_t SampleRegister(uint32_t, uint32_t) override {
        const bool sda_out = (StoredReg(kOffSdaOut / 2u) & kLineBit) != 0u;
        return sda_out && board_->SdaReleased() ? kLineBit : uint16_t{0u};
    }

private:
    NecUpd89041I2cBoard* board_ = nullptr;
};

}

REGISTER_SERVICE(NecUpd89041I2cLines);

}
