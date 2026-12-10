#include "casio_jx670_siu.h"

#include <cerfcore/boards/board_context.h>
#include "casio_jx670_companion.h"
#include "casio_jx670_family_id.h"

namespace cerfcore {

REGISTER_SERVICE(CasioJx670Siu);

bool CasioJx670Siu::ShouldRegister() {
    return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJx670;
}

void CasioJx670Siu::SetInterruptLine(bool pending) { emu_.Get<CasioJx670Companion>().SetSiuLevel(pending); }

}
