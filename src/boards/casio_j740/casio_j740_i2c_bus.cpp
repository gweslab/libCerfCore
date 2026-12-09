#include "../../peripherals/i2c/i2c_bit_bang_target.h"
#include "../../peripherals/nec_upd89041/nec_upd89041_i2c_board.h"

#include "casio_j740_eeprom.h"
#include "casio_j740_family_id.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/state_stream.h>

#include <optional>
#include <vector>

namespace cerfcore {

namespace {

class CasioJ740I2cBus : public NecUpd89041I2cBoard {
public:
    using NecUpd89041I2cBoard::NecUpd89041I2cBoard;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJ740;
    }

    void OnReady() override {
        eeprom_ = &emu_.Get<CasioJ740Eeprom>();
        target_.emplace(emu_.Get<GuestCpuReset>(), [this](bool released) { sda_released_ = released; },
                        std::vector<I2cSlave*>{eeprom_}, [this](uint8_t addr, bool read) {
                            emu_.Get<Fatal>().Die("BE-300 I2C bus: no device answers address 0x%02X (%s)", addr,
                                                  read ? "read" : "write");
                        });
    }

    void OnLines(bool scl, bool sda_out) override { target_->OnLines(scl, sda_out && sda_released_); }

    bool SdaReleased() const override { return sda_released_; }

    void SaveState(StateWriter& w) override {
        target_->SaveState(w);
        w.Write("i2c_sda_released", static_cast<uint8_t>(sda_released_));
        eeprom_->SaveState(w);
    }

    void RestoreState(StateReader& r) override {
        uint8_t v = 0;
        target_->RestoreState(r);
        r.Read("i2c_sda_released", v);
        sda_released_ = v != 0u;
        eeprom_->RestoreState(r);
    }

private:
    CasioJ740Eeprom*                eeprom_       = nullptr;
    std::optional<I2cBitBangTarget> target_;
    bool                            sda_released_ = true;
};

}

REGISTER_SERVICE_AS(CasioJ740I2cBus, NecUpd89041I2cBoard);

}
