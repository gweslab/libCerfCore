#pragma once

#include "../casio_companion_interrupts/casio_companion_interrupts.h"
#include "../casio_companion_usb/casio_companion_usb_control.h"
#include "nec_upd89041_source_unit.h"

namespace cerfcore {

class NecUpd89041UsbControl
    : public cerf_nec_upd89041_detail::NecUpd89041SourceUnit<CasioCompanionUsbControl, CasioCompanionInterrupts::kSourceUsb> {
public:
    using NecUpd89041SourceUnit::NecUpd89041SourceUnit;

    void    OnReady() override;
    uint8_t ReadByte(uint32_t addr) override;

    UsbDevicePort& DevicePort() { return unit_.Function(); }
};

}
