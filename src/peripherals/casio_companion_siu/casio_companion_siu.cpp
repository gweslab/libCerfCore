#include "casio_companion_siu.h"

namespace cerfcore {

CasioCompanionSiu::CasioCompanionSiu(CerfEmulator& emu) : Uart16550(emu, Config{}, Clock{kClockHz, 1u}) {}

uint8_t CasioCompanionSiu::ReadByte(uint32_t addr) {
    if (InUart(addr)) {
        if (!OnRegister(addr)) HaltUnsupportedAccess("ReadByte", addr, 0);
        return Uart16550::ReadByte(addr);
    }
    uint32_t value = 0u;
    if (control_.Read(addr - kCompanionBase, value) != CasioCompanionSiuControl::Access::kHandled) {
        HaltUnsupportedAccess("ReadByte", addr, 0);
    }
    return static_cast<uint8_t>(value);
}

void CasioCompanionSiu::WriteByte(uint32_t addr, uint8_t value) {
    if (InUart(addr)) {
        if (!OnRegister(addr)) HaltUnsupportedAccess("WriteByte", addr, value);
        Uart16550::WriteByte(addr, value);
        return;
    }
    switch (control_.Write(addr - kCompanionBase, value)) {
        case CasioCompanionSiuControl::Access::kHandled: return;
        case CasioCompanionSiuControl::Access::kReset:   Reset(); return;
        case CasioCompanionSiuControl::Access::kNotMine:
        case CasioCompanionSiuControl::Access::kRejected: HaltUnsupportedAccess("WriteByte", addr, value);
    }
}

uint32_t CasioCompanionSiu::ReadWord(uint32_t addr) {
    if (!InUart(addr)) HaltUnsupportedAccess("ReadWord", addr, 0);
    return Uart16550::ReadWord(addr);
}

void CasioCompanionSiu::WriteWord(uint32_t addr, uint32_t value) {
    if (!InUart(addr)) HaltUnsupportedAccess("WriteWord", addr, value);
    Uart16550::WriteWord(addr, value);
}

void CasioCompanionSiu::OnLineReset(ResetLineKind kind) {
    control_.PowerOn();
    Uart16550::OnLineReset(kind);
}

void CasioCompanionSiu::SaveState(StateWriter& w) {
    Uart16550::SaveState(w);
    control_.SaveState(w);
}

void CasioCompanionSiu::RestoreState(StateReader& r) {
    Uart16550::RestoreState(r);
    control_.RestoreState(r);
}

}
