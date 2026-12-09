#pragma once

#include <cerfcore/peripherals/peripheral_base.h>

#include "nec_upd89041_nand_ecc.h"

#include <cstdint>

namespace cerfcore {

class SmallPageNandFlash;

class NecUpd89041NandEngine : public Peripheral {
public:
    using Peripheral::Peripheral;

    bool ShouldRegister() override;
    void OnReady() override;

    uint32_t MmioBase() const override { return kBase; }
    uint32_t MmioSize() const override { return kSize; }

    uint32_t ReadWord(uint32_t addr) override;
    void     WriteWord(uint32_t addr, uint32_t value) override;
    void     WriteByte(uint32_t addr, uint8_t value) override;

    uint32_t StreamReadWord(uint32_t addr);
    uint8_t  StreamReadByte(uint32_t addr);
    bool     TransferEngineEnabled() const { return reg00_ != 0u; }
    void     StreamWriteByte(uint32_t addr, uint8_t value);
    void     StreamWriteHalf(uint32_t addr, uint16_t value);
    void     StreamWriteWord(uint32_t addr, uint32_t value);

    void SaveState(StateWriter& w) override;
    void RestoreState(StateReader& r) override;

private:
    static constexpr uint32_t kBase = 0x0A00A400u;
    static constexpr uint32_t kSize = 0xC4u;

    void     PowerOn();
    uint32_t ReadBus(uint32_t addr);
    void     WriteControl(uint32_t addr, uint32_t value);
    void     WriteBus(uint32_t addr, uint32_t value);
    void     WriteMode(uint32_t addr, uint32_t value);
    void     WriteStoredParity(uint32_t addr, uint32_t value);
    void     RequireDataPhase(const char* op, uint32_t addr);
    void     RequireEccResult(const char* op, uint32_t addr);
    void     RequireEccCheck(const char* op, uint32_t addr);
    void     StreamRead(uint32_t addr, uint8_t* bytes, uint32_t count);
    void     StreamWrite(uint32_t addr, const uint8_t* bytes, uint32_t count);

    SmallPageNandFlash* chip_ = nullptr;
    NecUpd89041NandEcc  ecc_;
    uint32_t            reg00_    = 0;
    uint32_t            reg08_    = 0;
    uint32_t            reg0c_    = 0;
    uint32_t            enable_   = 0;
    uint32_t            control_  = 0;
    uint32_t            mode_     = 0;
    uint32_t            streamed_ = 0;
};

}
