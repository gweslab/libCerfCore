#include "../socs/vr41xx/vr41xx_giu.h"
#include "../socs/vr41xx/vr41xx_serial_wiring.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/boards/board_context.h>
#include "casio_jx530/casio_jx530_family_id.h"
#include "casio_tomcat/casio_tomcat_family_id.h"

namespace cerfcore {

namespace {

constexpr char kSerialPortId[]    = "serial_port";
constexpr char kSerialPortLabel[] = "COM1";

class CasioSerialWiring : public Vr41xxGpioSuppliedSerialWiring {
public:
    using Vr41xxGpioSuppliedSerialWiring::Vr41xxGpioSuppliedSerialWiring;

    bool ShouldRegister() override {
        const auto family = emu_.Get<BoardContext>().GetBoardFamilyId();
        return family == BoardFamilyId::CasioTomcat || family == BoardFamilyId::CasioJx530;
    }

    std::optional<Vr41xxSerialModem> ForSiu() const override {
        return Vr41xxSerialModem({kSerialPortId, kSerialPortLabel}, Vr41xxGiu::kDcdPin);
    }

protected:
    int SupplyGpio() const override { return 38; }
};

}

REGISTER_SERVICE_AS(CasioSerialWiring, Vr41xxSerialWiring);

}
