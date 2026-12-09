#pragma once

#include "../../peripherals/nand/small_page_nand_image.h"
#include "../../peripherals/nand/small_page_nand_overlay.h"
#include <cerfcore/core/service.h>

namespace cerfcore {

class CasioJ740NandStore : public Service {
public:
    static constexpr const char* kPartName = "Samsung K9F2808U0B";

    explicit CasioJ740NandStore(CerfEmulator& emu);

    bool ShouldRegister() override;
    void OnReady() override;

    SmallPageNandOverlay& Store() { return overlay_; }

private:
    SmallPageNandImage   image_;
    SmallPageNandOverlay overlay_{image_};
};

}
