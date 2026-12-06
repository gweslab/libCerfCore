#include "../../core/board_parts.h"
#include "../../socs/pxa27x/pxa27x_power_i2c_device.h"
#include "maxim_max1586_part_id.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/log.h>
#include <cerfcore/state/state_stream.h>

namespace cerfcore {

namespace {

/* MAX1586/MAX1587 data sheet, Tables 2 and 3. Galaxy's OAL uses the
   write-only SEND BYTE protocol with SRAD low (wire address 0x28). */
class Max1586PowerI2c : public Pxa27xPowerI2cDevice {
public:
    using Pxa27xPowerI2cDevice::Pxa27xPowerI2cDevice;

    bool ShouldRegister() override {
        return emu_.Get<BoardParts>().Has(PartId::MaximMax1586Compatible);
    }

    bool MatchesAddress(uint8_t address) const override { return address == 0x14u; }
    bool AcceptsAddress(uint8_t address, bool reading) const override {
        return !reading && MatchesAddress(address);
    }

    void TxnStart(uint8_t) override { received_command_ = false; }
    void BusStop() override { received_command_ = false; }
    uint8_t TxnReadByte(uint8_t) override { return 0xFFu; }

    bool TxnWriteByte(uint8_t, uint8_t command) override {
        if (received_command_) return false;
        received_command_ = true;
        if ((command & 0x20u) == 0u) {
            core_voltage_code_ = command & 0x1Fu;
            LOG(SocClkpwr, "MAX1586: core voltage command 0x%02X (%u mV nominal)\n",
                unsigned(command), 700u + 25u * core_voltage_code_);
        } else {
            sim_voltage_code_ = command & 0x03u;
            LOG(SocClkpwr, "MAX1586: SIM voltage command 0x%02X\n", unsigned(command));
        }
        return true;
    }

    void SaveState(StateWriter& w) override {
        w.Write("pmic_core_voltage_code", core_voltage_code_);
        w.Write("pmic_sim_voltage_code", sim_voltage_code_);
        w.Write("pmic_received_command", received_command_);
    }

    void RestoreState(StateReader& r) override {
        r.Read("pmic_core_voltage_code", core_voltage_code_);
        r.Read("pmic_sim_voltage_code", sim_voltage_code_);
        r.Read("pmic_received_command", received_command_);
    }

private:
    uint8_t core_voltage_code_ = 24;  // 1.3 V power-on setting.
    uint8_t sim_voltage_code_ = 0;
    bool received_command_ = false;
};

}

REGISTER_SERVICE_AS(Max1586PowerI2c, Pxa27xPowerI2cDevice);

}
