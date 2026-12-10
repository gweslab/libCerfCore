#pragma once

#include <cerfcore/peripherals/peripheral_base.h>

#include "../casio_pc_card_socket/casio_pc_card_status.h"
#include "../pcmcia/pcmcia_slot.h"

#include <cstdint>

namespace cerfcore {

class StateReader;
class StateWriter;

class CasioCompanionPcCard : public Peripheral, public PcmciaSlotHost {
public:
    explicit CasioCompanionPcCard(CerfEmulator& emu);

    bool ShouldRegister() override;
    void OnReady() override;
    void OnShutdown() override;

    uint32_t MmioBase() const override;
    uint32_t MmioSize() const override;

    uint8_t  ReadByte (uint32_t addr) override;
    void     WriteByte(uint32_t addr, uint8_t value) override;
    uint16_t ReadHalf (uint32_t addr) override;
    void     WriteHalf(uint32_t addr, uint16_t value) override;

    void SetRegSpace(bool on);
    void SetSocketPower(bool on);
    void SetResetStrobe(bool on);

    uint8_t  ReadIo8  (uint32_t off);
    uint16_t ReadIo16 (uint32_t off);
    void     WriteIo8 (uint32_t off, uint8_t  value);
    void     WriteIo16(uint32_t off, uint16_t value);

    uint16_t StatusReg() const;

    void OnCardDetectChanged(PcmciaSlot& slot) override;
    void OnReadyIreqLow     (PcmciaSlot& slot) override;
    void OnReadyIreqHigh    (PcmciaSlot& slot) override;
    void OnStatusChange     (PcmciaSlot& slot, bool asserted) override;
    uint8_t UndrivenDataLane() const override { return kUnstatedUndrivenDataLane; }

    void SaveState(StateWriter& w) override;
    void RestoreState(StateReader& r) override;
    void PostRestore() override;

private:
    void DriveIreq(bool high);
    void DriveStatusChange(bool high);
    void DriveCardDetect();

    PcmciaSlot        slot0_;
    bool              reg_space_ = false;
    CasioPcCardStatus status_;
};

}
