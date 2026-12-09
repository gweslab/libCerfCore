#include "../vr41xx/vr4122_layout_bcu.h"
#include "../vr41xx/vr41xx_wide_access.h"

#include "vr4131_id.h"
#include "vr4131_rom_space.h"

namespace cerfcore {

namespace {

using cerf_reg_window_detail::OtherReset;
using cerf_reg_window_detail::ReadKind;
using cerf_reg_window_detail::RegSpec;
using cerf_reg_window_detail::RegWindowModel;
using cerf_reg_window_detail::WriteKind;

constexpr RegSpec kUnassigned{ReadKind::kZero, WriteKind::kDrop, 0x0000u, 0x0000u, 0xFFFFu};

constexpr RegWindowModel kModel = {
    0x0F000000u,
    0x20u,
    16u,
    true,
    {
        {ReadKind::kStored, WriteKind::kStored, 0x355Cu, 0x0000u, 0xCAA2u},
        kUnassigned,
        {ReadKind::kStored, WriteKind::kStored, 0x7777u, 0x1111u, 0x8888u},
        {ReadKind::kStored, WriteKind::kStored, 0x300Fu, 0x300Fu, 0xCFF0u},
        {ReadKind::kStored, WriteKind::kStored, 0x3FFFu, 0x3FFFu, 0xC000u},
        {ReadKind::kStored, WriteKind::kStored, 0x3FFFu, 0x3FFFu, 0xC000u},
        kUnassigned,
        kUnassigned,
        {ReadKind::kSampled, WriteKind::kFatal},
        kUnassigned,
        {ReadKind::kSampled, WriteKind::kFatal},
        {ReadKind::kStored, WriteKind::kStored, 0x308Bu, 0x3808u, 0xC774u, OtherReset::kRetain},
        kUnassigned,
        kUnassigned,
        kUnassigned,
        kUnassigned,
    },
};

using Vr4131BcuWindow = Vr41xxDwordAsHalves<Vr4122LayoutBcu<SocId::Vr4131, kModel, 0x5000u>>;

constexpr uint32_t kRomSizeSlot = 0x04u / 2u;

class Vr4131Bcu : public Vr4131BcuWindow {
public:
    using Vr4131BcuWindow::Vr4131BcuWindow;

    void OnReady() override {
        rom_space_ = &emu_.Get<Vr4131RomSpace>();
        Vr4131BcuWindow::OnReady();
        PublishRomSize();
    }

    void RestoreState(StateReader& r) override {
        Vr4131BcuWindow::RestoreState(r);
        PublishRomSize();
    }

protected:
    void AfterReset() override {
        Vr4131BcuWindow::AfterReset();
        PublishRomSize();
    }

    void AfterStore(uint32_t i) override {
        Vr4131BcuWindow::AfterStore(i);
        if (i == kRomSizeSlot) PublishRomSize();
    }

private:
    void PublishRomSize() { rom_space_->SetRomSize(StoredReg(kRomSizeSlot)); }

    Vr4131RomSpace* rom_space_ = nullptr;
};

}

REGISTER_SERVICE(Vr4131Bcu);

}
