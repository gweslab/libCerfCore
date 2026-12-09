#include "vr41xx_piu_parameters.h"

#include "vr41xx_piu_regs.h"

#include <cerfcore/state/state_stream.h>

namespace cerfcore {

namespace cerf_vr41xx_piu_detail {

Vr41xxPiuParameters::Vr41xxPiuParameters(uint16_t sivl_power_on) : sivl_power_on_(sivl_power_on) {
    Reset();
}

std::optional<uint16_t> Vr41xxPiuParameters::Read(uint32_t offset) const {
    switch (offset) {
        case kOffSivl:
            return sivl_;
        case kOffStbl:
            return stbl_;
        case kOffCmd:
            return cmd_;
        case kOffAscn:
            return ascn_;
        case kOffAmsk:
            return amsk_;
        default:
            return std::nullopt;
    }
}

bool Vr41xxPiuParameters::Write(uint32_t offset, uint16_t value) {
    switch (offset) {
        case kOffSivl:
            sivl_ = value & 0x07FFu;
            return true;
        case kOffStbl:
            stbl_ = value & 0x003Fu;
            return true;
        case kOffCmd:
            cmd_ = value & 0x1FFFu;
            return true;
        case kOffAscn:
            ascn_ = value & 0x0003u;
            return true;
        case kOffAmsk:
            amsk_ = value & 0x00FFu;
            return true;
        default:
            return false;
    }
}

void Vr41xxPiuParameters::Reset() {
    sivl_ = sivl_power_on_;
    stbl_ = kStblPowerOn;
    cmd_  = kCmdPowerOn;
    ascn_ = 0;
    amsk_ = 0;
}

void Vr41xxPiuParameters::ClearAdPortScanStart() {
    ascn_ &= ~kAdpsStart;
}

void Vr41xxPiuParameters::Save(StateWriter& w) const {
    w.Write("sivl", sivl_);
    w.Write("stbl", stbl_);
    w.Write("cmd", cmd_);
    w.Write("ascn", ascn_);
    w.Write("amsk", amsk_);
}

void Vr41xxPiuParameters::Restore(StateReader& r) {
    r.Read("sivl", sivl_);
    r.Read("stbl", stbl_);
    r.Read("cmd", cmd_);
    r.Read("ascn", ascn_);
    r.Read("amsk", amsk_);
}

}

}
