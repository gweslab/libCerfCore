#include <cerfcore/boards/board_context.h>

#include "casio_j740_family_id.h"
#include <cerfcore/core/cerf_emulator.h>

namespace cerfcore {

namespace {

class CasioJ740Context : public BoardContext {
public:
    using BoardContext::BoardContext;

    std::string_view GetBoardFamilyId() const override { return BoardFamilyId::CasioJ740; }
    uint32_t         GuestAdditionsWindowBase() const override { return kGuestAdditionsWindowBase; }

private:
    static constexpr uint32_t kGuestAdditionsWindowBase = 0x10000000u;
};

}

REGISTER_SERVICE_AS(CasioJ740Context, BoardContext);

}
