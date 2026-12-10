#include <cerfcore/boards/board_context.h>

#include "casio_jx530_family_id.h"
#include <cerfcore/core/cerf_emulator.h>

namespace cerfcore {

namespace {

class CasioJx530Context : public BoardContext {
public:
    using BoardContext::BoardContext;

    std::string_view GetBoardFamilyId() const override { return BoardFamilyId::CasioJx530; }
    uint32_t         GuestAdditionsWindowBase() const override { return 0x0D000000u; }
};

}

REGISTER_SERVICE_AS(CasioJx530Context, BoardContext);

}
