#pragma once

#include <cerfcore/peripherals/peripheral_base.h>

#include "../../peripherals/casio_companion_a0c4/casio_companion_a0c4_registers.h"
#include "../../peripherals/casio_companion_audio/casio_companion_audio.h"
#include "../../peripherals/casio_companion_audio/casio_companion_codec_port.h"
#include "../../peripherals/casio_companion_clock_gates/casio_companion_clock_gates.h"
#include "../../peripherals/casio_companion_comm_mode/casio_companion_comm_mode.h"
#include "../../peripherals/casio_companion_eeprom/casio_companion_eeprom_control.h"
#include "../../peripherals/casio_companion_interrupts/casio_companion_interrupts.h"
#include "../../peripherals/casio_companion_siu/casio_companion_serial_dock_pin.h"
#include "../../peripherals/casio_companion_siu/casio_companion_serial_latches.h"
#include "../../peripherals/casio_companion_usb/casio_companion_usb_control.h"
#include "../../peripherals/casio_companion_keys/casio_companion_keys.h"
#include "../../peripherals/casio_companion_touch/casio_companion_touch.h"
#include "casio_jx670_display.h"
#include "casio_jx670_eeprom_port.h"
#include "casio_jx670_siu.h"
#include "casio_jx670_socket.h"

#include <atomic>
#include <cstdint>
#include <mutex>

namespace cerfcore {

/* Casio companion ASIC in External I/O area 2 (IOCS0#), PA 0x0A000000 (kseg1
   0xAA000000; VR4131 UM U15350EJ2V0UM Fig 3-1 p75); registers from
   nk_main_kernel.exe sub_9F032B60, sub_9F0389EC, sub_9F03445C, sub_9F0346B0,
   and ddi.dll sub_FC5538/sub_FC4E38. */
class CasioJx670Companion : public Peripheral {
public:
    using Peripheral::Peripheral;

    bool ShouldRegister() override;
    void OnReady() override;
    void OnShutdown() override { audio_.Shutdown(); }

    uint32_t MmioBase() const override { return kBase; }
    uint32_t MmioSize() const override { return kWindowSize; }

    uint8_t  ReadByte (uint32_t addr) override;
    uint16_t ReadHalf (uint32_t addr) override;
    uint32_t ReadWord (uint32_t addr) override;
    void     WriteByte(uint32_t addr, uint8_t  value) override;
    void     WriteHalf(uint32_t addr, uint16_t value) override;
    void     WriteWord(uint32_t addr, uint32_t value) override;

    void SaveState(StateWriter& w) override;
    void RestoreState(StateReader& r) override;
    void PostRestore() override;

    void SetSiuLevel(bool level);

    void SetTouchPen(bool down, int x, int y) { touch_.SetPen(down, x, y); }
    void TouchCaptureLost() { touch_.OnCaptureLost(); }

    bool IsDisplayEnabled() const { return display_.IsDisplayEnabled(); }
    uint32_t GuestW()      const { return display_.GuestW(); }
    uint32_t GuestH()      const { return display_.GuestH(); }
    uint32_t StrideBytes() const { return display_.StrideBytes(); }
    const uint8_t* FbBytes() const { return display_.FbBytes(); }

private:
    void PowerOnRegisters();

    static constexpr uint32_t kBase       = 0x0A000000u;
    static constexpr uint32_t kWindowSize = 0x00240000u;

    void WriteReg(uint32_t off, uint32_t value);
    template <class Unit>
    bool WriteUnit(Unit& unit, uint32_t off, uint32_t value);
    template <class Unit>
    bool WriteLineUnit(Unit& unit, uint32_t off, uint32_t value);
    void UpdateIrqLine();
    uint32_t RawSources() const;

    CasioCompanionAudio audio_{emu_};
    CasioCompanionCodecPort codec_;
    CasioJx670Display display_;
    CasioJx670EepromPort eeprom_;
    CasioCompanionEepromControl eeprom_control_;
    CasioCompanionKeys keys_;
    CasioJx670Socket socket_;
    CasioJx670Siu* siu_ = nullptr;
    CasioCompanionSerialLatches latches_;
    CasioCompanionTouch touch_;

    /* nk_main_kernel.exe sub_9F03C104 @0x9F03C120, sub_9F03C140 @0x9F03C160,
       @0x9F033174/@0x9F0331B8. */
    uint32_t mbox_cmd_ = 0;
    /* nk_main_kernel.exe sub_9F0389EC @0x9F0389EC */
    uint32_t ctrl8904_ = 0;
    CasioCompanionSerialDockPin dock_pin_;
    uint32_t reg_a0dc_ = 0;
    /* nk_main_kernel.exe sub_9F08EE0C @0x9F08EE28/@0x9F08EE34. */
    uint16_t intcfg8404_ = 0;
    std::mutex irq_mtx_;
    /* nk_main_kernel.exe @0x9F033118/@0x9F033130 (0x0910), @0x9F0331D8-0x9F0331F0
       (0x0900/0x0908/0x090C). */
    uint32_t sib_regs_[5] = {};
    CasioCompanionInterrupts interrupts_;
    CasioCompanionA0c4Registers a0c4_;
    CasioCompanionClockGates gates_;
    CasioCompanionUsbControl usb_;
    CasioCompanionCommMode comm_;
};

}
