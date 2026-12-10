#include "../vr41xx/vr41xx_pmu_impl.h"

#include <cerfcore/core/cerf_emulator.h>

#include <cstdint>
#include "vr4102_id.h"

namespace cerfcore {

namespace {

using cerf_vr41xx_pmu_detail::Vr41xxPmuBase;
using cerf_vr41xx_pmu_detail::Vr41xxPmuModel;

/* VR4102 PMU (Power Management Unit), Internal I/O Space 2, 0x0B0000A0-0x0B0000BF
   (UM Table 15-4): PMUINTREG@0x00, PMUCNTREG@0x02, PMUINT2REG@0x04,
   PMUCNT2REG@0x06, 16-bit. */
constexpr Vr41xxPmuModel kModel = {
    /*base=*/0x0B0000A0u,
    /*size=*/0x20u,
    /* PMUINTREG bit classes (UM p328-329). */
    /*int_w1c=*/0xF33Fu,
    /*int_sw_rw=*/0x00C0u,      /* D7 BATTLOCK, D6 CARDLOCK */
    /* Cold power-on is the RTC-domain reset (UM Table 15-1 + p328 reset column), and
       guest nk.exe start() (0x9F001CA4: read PMUINTREG, isolate D4, branch) requires
       D4 set to take the cold-boot path. */
    /*int_power_on=*/0x0010u,   /* RTCRST: D4 RTCRST */
    /* PMUCNTREG (UM p331): D15-8 GPIO3-0 MSK/TRG + D7 STANDBY + D2 HALTIMERRST R/W;
       D6-3/D0 reserved "write 0 ... 0 is returned after a read", D1 reserved "write 1
       ... 1 is returned". */
    /*cnt_writable=*/0xFF84u,
    /*cnt_fixed_read=*/0x0002u,
    /*cnt_power_on=*/0x8802u,   /* RTCRST: GPIO3MSK(D15) + GPIO3TRG(D11) + D1 */
    0u,
    0u,
    0x0008u,   /* D3 RSTSW  (reset switch / soft reset) */
    0x0010u,   /* D4 RTCRST (RTC-domain / cold reset)   */
    /* "Recovery from reset status occurs when the POWER pin is asserted" (UM 7.1.4), and
       PMUINTREG D0 POWERSWINTR is "POWER switch interrupt detection. Cleared to 0 when 1 is
       written" with no Hibernate exclusion (UM 15.2.1, p329). */
    0x0001u,
    0x0079u,
    /* UM 15.2.1 p328: PMUINTREG "Other resets" row 0 in D15-D0. */
    0x0000u,
    0x0004u,   /* UM 15.2.1 p329: D2 DMSRST "Deadman's switch interrupt detection" */
};

constexpr cerf_vr41xx_pmu_detail::Vr41xxPmu2Model kModel2 = {
    .int2_w1c           = 0xF000u,
    .int2_write_zero    = 0x0FFFu,
    .cnt2_writable      = 0xFF00u,
    .cnt2_write_zero    = 0x00FFu,
    .cnt2_held_on_reset = 0x0000u,
    .cnt2_soft_reset    = 0u,
};

class Vr4102Pmu : public Vr41xxPmuBase<SocId::Vr4102, kModel, kModel2> {
public:
    using Vr41xxPmuBase::Vr41xxPmuBase;
};

}  /* namespace */

REGISTER_SERVICE_AS(Vr4102Pmu, Vr41xxPmu);

}
