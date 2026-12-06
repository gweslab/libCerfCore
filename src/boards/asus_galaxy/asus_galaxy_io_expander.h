#pragma once

#include "../../socs/pxa27x/pxa27x_i2c_device.h"

namespace cerfcore {

class AsusGalaxyIoExpander final : public Pxa27xI2cDevice {
public:
    using Pxa27xI2cDevice::Pxa27xI2cDevice;

    enum class FrontKey : uint8_t { End = 12, Call = 13, Clear = 14, Start = 15 };

    bool ShouldRegister() override;
    void OnReady() override;
    bool MatchesAddress(uint8_t address) const override;
    void TxnStart(uint8_t address) override;
    bool TxnWriteByte(uint8_t address, uint8_t byte) override;
    uint8_t TxnReadByte(uint8_t address) override;
    void SaveState(StateWriter& w) override;
    void RestoreState(StateReader& r) override;
    void PostRestore() override;

    void SetCardPresent(bool present);
    void SetFrontKeyPressed(FrontKey key, bool pressed);

private:
    uint16_t InputPins() const;
    void UpdateInterrupt();

    uint16_t output_ = 0xFFFFu;
    uint16_t polarity_ = 0u;
    uint16_t direction_ = 0xFFFFu;
    uint16_t observed_ = 0xFFFFu;
    uint16_t pressed_front_keys_ = 0u;
    uint8_t command_ = 0u;
    uint8_t port_ = 0u;
    bool awaiting_command_ = true;
    bool card_present_ = false;
};

}
