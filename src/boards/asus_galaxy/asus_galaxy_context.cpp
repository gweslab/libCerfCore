#include <cerfcore/boards/board_context.h>

#include "asus_galaxy_family_id.h"
#include <cerfcore/core/cerf_emulator.h>

namespace cerfcore {

namespace {

class AsusGalaxyContext : public BoardContext {
public:
    using BoardContext::BoardContext;

    std::string_view GetBoardFamilyId() const override {
        return BoardFamilyId::AsusGalaxy;
    }
};

}

REGISTER_SERVICE_AS(AsusGalaxyContext, BoardContext);

}
