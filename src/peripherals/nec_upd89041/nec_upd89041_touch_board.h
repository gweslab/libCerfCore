#pragma once

#include "../casio_companion_touch/casio_companion_touch.h"
#include <cerfcore/core/service.h>

namespace cerfcore {

class NecUpd89041TouchBoard : public Service {
public:
    using Service::Service;

    virtual CasioCompanionTouch::PanelPoint PanelToAdc(int panel_x, int panel_y) const = 0;
};

}
