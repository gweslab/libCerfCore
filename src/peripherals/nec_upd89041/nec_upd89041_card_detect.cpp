#include "nec_upd89041_pin_detectors.h"
#include "nec_upd89041_window.h"

namespace cerfcore {

namespace {

using namespace cerf_nec_upd89041_detail;

constexpr uint32_t kOffSlotStatus    = 0x00u;
constexpr uint32_t kOffSocket1Detect = 0x08u;
constexpr uint32_t kOffDockLevels    = 0x10u;

constexpr uint16_t kNoCard          = 0x0008u;
constexpr uint16_t kDockLevelsFixed = 0x000Cu;
constexpr uint16_t kDockCarrierHigh = 0x0001u;
constexpr uint16_t kStatusMode      = 0x0004u;

constexpr RegWindowModel CardDetectModel() {
    RegWindowModel m = WordWindow(0x0A001000u, 0x40u);
    SetGuardedWord(m, kOffSlotStatus, {.inputs = kNoCard, .settable = kStatusMode});
    SetGuardedWord(m, kOffSocket1Detect, {.inputs = kNoCard, .settable = kStatusMode});
    SetWord(m, kOffDockLevels, ReadKind::kSampled, WriteKind::kFatal);
    return m;
}

constexpr RegWindowModel kCardDetectModel = CardDetectModel();

class NecUpd89041CardDetect : public NecUpd89041Window<kCardDetectModel> {
public:
    using NecUpd89041Window::NecUpd89041Window;

    void OnReady() override {
        pins_ = &emu_.Get<NecUpd89041PinDetectors>();
        NecUpd89041Window::OnReady();
    }

protected:
    uint16_t SampleRegister(uint32_t i, uint32_t addr) override {
        if (i != kOffDockLevels / 2u) return NecUpd89041Window::SampleRegister(i, addr);
        return static_cast<uint16_t>(kDockLevelsFixed | (pins_->DockLevel() ? kDockCarrierHigh : 0u));
    }

private:
    NecUpd89041PinDetectors* pins_ = nullptr;
};

}

REGISTER_SERVICE(NecUpd89041CardDetect);

}
