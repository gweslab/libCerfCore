#include "asus_galaxy_family_id.h"
#include "../../peripherals/wolfson_wm9713/wm9713_codec.h"
#include "../../socs/pxa27x/pxa27x_gpio.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/host/host_presentation.h>
#include <cerfcore/host/touch_input.h>

#include <algorithm>
#include <cmath>

namespace cerfcore {

namespace {

constexpr uint32_t kPenDetectGpio = 113;
constexpr uint16_t kFactoryLeftAdc = 315;
constexpr uint16_t kFactoryRightAdc = 3889;
constexpr uint16_t kFactoryTopAdc = 3791;
constexpr uint16_t kFactoryBottomAdc = 216;

class AsusGalaxyTouchInput : public TouchInput {
public:
    using TouchInput::TouchInput;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::AsusGalaxy;
    }

    void OnReady() override {
        codec_ = &emu_.Get<Wm9713Codec>();
        gpio_ = &emu_.Get<Pxa27xGpio>();
        gpio_->SetInputLevel(kPenDetectGpio, false);
        codec_->SetPenLineObserver([this](bool down) { gpio_->SetInputLevel(kPenDetectGpio, down); });
    }

    void PenDown(int x, int y) override {
        PenMove(x, y);
        codec_->QueuePenEdge(true);
    }

    void PenMove(int x, int y) override {
        auto& presentation = emu_.Get<HostPresentation>();
        codec_->SetPenPosition(ToAdc(x, presentation.SurfaceWidth(), kFactoryLeftAdc, kFactoryRightAdc),
                               ToAdc(y, presentation.SurfaceHeight(), kFactoryTopAdc, kFactoryBottomAdc));
    }

    void PenUp(int x, int y) override {
        PenMove(x, y);
        codec_->QueuePenEdge(false);
    }

    void CaptureLost() override { codec_->QueuePenEdge(false); }

    // The stock first-run wizard may take more than a minute to appear.
    std::chrono::seconds BootCalibrationWindow() const override { return std::chrono::seconds{180}; }

private:
    static uint16_t ToAdc(int coord, uint32_t extent, uint16_t first, uint16_t last) {
        if (extent <= 1u) return first;
        const double position = std::clamp(static_cast<double>(coord) / (extent - 1u), 0.0, 1.0);
        return static_cast<uint16_t>(std::lround(std::lerp(first, last, position)));
    }

    Wm9713Codec* codec_ = nullptr;
    Pxa27xGpio* gpio_ = nullptr;
};

}

REGISTER_SERVICE_AS(AsusGalaxyTouchInput, TouchInput);

}
