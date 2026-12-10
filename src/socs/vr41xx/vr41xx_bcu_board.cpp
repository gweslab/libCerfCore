#include "vr41xx_bcu_board.h"

#include <cerfcore/core/cerf_emulator.h>
#include "../../boards/dbus32_param_id.h"
#include "../../boards/pin_level_values.h"
#include "../../core/board_config.h"

namespace cerfcore {

bool Vr41xxBcuBoard::Dbus32() const {
    return emu_.Get<BoardConfig>().Enum(BoardConfigParamId::Dbus32, kPinLevelValues);
}

}
