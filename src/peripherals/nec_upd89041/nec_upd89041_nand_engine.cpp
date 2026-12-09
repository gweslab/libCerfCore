#include "nec_upd89041_nand_engine.h"

#include "../../core/board_parts.h"
#include "../nand/small_page_nand_flash.h"
#include "../peripheral_dispatcher.h"
#include "nec_upd89041_nand_chip.h"
#include "nec_upd89041_part_id.h"
#include <cerfcore/core/byte_order.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/state_stream.h>

namespace cerfcore {

REGISTER_SERVICE(NecUpd89041NandEngine);

namespace {

constexpr uint32_t kOffReg00        = 0x00u;
constexpr uint32_t kOffReg08        = 0x08u;
constexpr uint32_t kOffReg0C        = 0x0Cu;
constexpr uint32_t kOffEnable       = 0x10u;
constexpr uint32_t kOffControl      = 0x14u;
constexpr uint32_t kOffBus          = 0x20u;
constexpr uint32_t kOffCycleStatus  = 0x30u;
constexpr uint32_t kOffReady        = 0x40u;
constexpr uint32_t kOffStart        = 0x60u;
constexpr uint32_t kOffMode         = 0x64u;
constexpr uint32_t kOffStoredParity = 0x68u;
constexpr uint32_t kOffResultFirst  = 0xA0u;
constexpr uint32_t kOffResultLast   = 0xACu;
constexpr uint32_t kOffEccStatus    = 0xC0u;

constexpr uint32_t kControlCle      = 0x1u;
constexpr uint32_t kControlSelected = 0x2u;
constexpr uint32_t kControlAle      = 0x4u;
constexpr uint32_t kControlIdle     = 0x0u;
constexpr uint32_t kControlData     = kControlSelected;
constexpr uint32_t kControlCommand  = kControlSelected | kControlCle;
constexpr uint32_t kControlAddress  = kControlSelected | kControlAle;

constexpr uint32_t kModeIdle       = 0u;
constexpr uint32_t kModeEccCheck   = 1u;
constexpr uint32_t kModeReadPlain  = 4u;
constexpr uint32_t kModeReadEcc    = 5u;
constexpr uint32_t kModeWritePlain = 6u;
constexpr uint32_t kModeWriteEcc   = 7u;

constexpr uint32_t kStartTransfer   = 1u;
constexpr uint32_t kCycleStatusIdle = 1u;
constexpr uint32_t kReady           = 1u;
constexpr uint32_t kBusByteMask     = 0xFFu;
constexpr uint32_t kStreamWordBytes = 4u;

}

bool NecUpd89041NandEngine::ShouldRegister() {
    return emu_.Get<BoardParts>().Has(PartId::NecUpd89041);
}

void NecUpd89041NandEngine::OnReady() {
    chip_ = &emu_.Get<NecUpd89041NandChip>().Chip();
    emu_.Get<PeripheralDispatcher>().Register(this);
    emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind kind) {
        if (kind == ResetLineKind::Rtc) PowerOn();
    });
}

void NecUpd89041NandEngine::PowerOn() {
    reg00_    = 0;
    reg08_    = 0;
    reg0c_    = 0;
    enable_   = 0;
    control_  = kControlIdle;
    mode_     = kModeIdle;
    streamed_ = 0;
    ecc_.Reset();
}

uint32_t NecUpd89041NandEngine::ReadWord(uint32_t addr) {
    const uint32_t off = addr - kBase;
    switch (off) {
        case kOffBus:         return ReadBus(addr);
        case kOffCycleStatus: return kCycleStatusIdle;
        case kOffReady:       return kReady;
        case kOffEccStatus:
            RequireEccCheck("ECC status read", addr);
            return ecc_.Mismatch() ? 1u : 0u;
        default: break;
    }
    if (off >= kOffResultFirst && off <= kOffResultLast && (off & 3u) == 0) {
        RequireEccResult("ECC result read", addr);
        return ecc_.ResultHalf((off - kOffResultFirst) / 4u);
    }
    HaltUnsupportedAccess("NAND engine ReadWord", addr, 0);
}

void NecUpd89041NandEngine::WriteWord(uint32_t addr, uint32_t value) {
    switch (addr - kBase) {
        case kOffReg00: reg00_ = value; return;
        case kOffReg08: reg08_ = value; return;
        case kOffReg0C: reg0c_ = value; return;
        case kOffEnable:
            if (value > 1u) break;
            enable_ = value;
            return;
        case kOffControl:      WriteControl(addr, value); return;
        case kOffBus:          WriteBus(addr, value); return;
        case kOffMode:         WriteMode(addr, value); return;
        case kOffStoredParity: WriteStoredParity(addr, value); return;
        case kOffStart:
            if (value != kStartTransfer) break;
            ecc_.Reset();
            streamed_ = 0;
            return;
        default: break;
    }
    HaltUnsupportedAccess("NAND engine WriteWord", addr, value);
}

void NecUpd89041NandEngine::WriteByte(uint32_t addr, uint8_t value) {
    if (addr - kBase != kOffBus) HaltUnsupportedAccess("NAND engine WriteByte", addr, value);
    WriteBus(addr, value);
}

void NecUpd89041NandEngine::WriteControl(uint32_t addr, uint32_t value) {
    const bool known = value == kControlIdle || value == kControlData || value == kControlCommand ||
                       value == kControlAddress;
    if (!known || (value != kControlIdle && enable_ == 0))
        HaltUnsupportedAccess("NAND engine control write", addr, value);
    const bool was_selected = (control_ & kControlSelected) != 0;
    control_                = value;
    if (was_selected && !(value & kControlSelected)) chip_->Deselect();
}

void NecUpd89041NandEngine::WriteBus(uint32_t addr, uint32_t value) {
    if (enable_ == 0 || value > kBusByteMask) HaltUnsupportedAccess("NAND engine bus write", addr, value);
    switch (control_) {
        case kControlCommand: chip_->Command(static_cast<uint8_t>(value)); return;
        case kControlAddress: chip_->Address(static_cast<uint8_t>(value)); return;
        default:              HaltUnsupportedAccess("NAND engine bus write", addr, value);
    }
}

uint32_t NecUpd89041NandEngine::ReadBus(uint32_t addr) {
    RequireDataPhase("bus read", addr);
    return chip_->ReadData();
}

void NecUpd89041NandEngine::WriteMode(uint32_t addr, uint32_t value) {
    switch (value) {
        case kModeEccCheck:
            ecc_.BeginStoredParity();
            break;
        case kModeIdle:
        case kModeReadPlain:
        case kModeReadEcc:
        case kModeWritePlain:
        case kModeWriteEcc:
            break;
        default:
            HaltUnsupportedAccess("NAND engine mode write", addr, value);
    }
    mode_ = value;
}

void NecUpd89041NandEngine::WriteStoredParity(uint32_t addr, uint32_t value) {
    if (mode_ != kModeEccCheck || ecc_.StoredParityComplete() || value > NecUpd89041NandEcc::kWordMask)
        HaltUnsupportedAccess("NAND engine stored parity write", addr, value);
    ecc_.FeedStoredParity(static_cast<uint16_t>(value));
}

void NecUpd89041NandEngine::RequireDataPhase(const char* op, uint32_t addr) {
    if (enable_ == 0 || control_ != kControlData)
        emu_.Get<Fatal>().Die("NAND engine: %s at 0x%08X with enable %u and control 0x%X", op, addr, enable_,
                              control_);
}

void NecUpd89041NandEngine::RequireEccCheck(const char* op, uint32_t addr) {
    if (mode_ != kModeEccCheck || !ecc_.StoredParityComplete())
        emu_.Get<Fatal>().Die("NAND engine: %s at 0x%08X in mode %u with %u of %u parity words fed", op,
                              addr, mode_, ecc_.StoredParityCount(), NecUpd89041NandEcc::kParityWords);
}

void NecUpd89041NandEngine::RequireEccResult(const char* op, uint32_t addr) {
    if (mode_ == kModeWritePlain && ecc_.StoredParityCount() == 0) return;
    RequireEccCheck(op, addr);
}

uint32_t NecUpd89041NandEngine::StreamReadWord(uint32_t addr) {
    uint8_t bytes[kStreamWordBytes];
    StreamRead(addr, bytes, kStreamWordBytes);
    return cerf::le::U32(bytes);
}

uint8_t NecUpd89041NandEngine::StreamReadByte(uint32_t addr) {
    uint8_t byte = 0;
    StreamRead(addr, &byte, 1u);
    return byte;
}

void NecUpd89041NandEngine::StreamRead(uint32_t addr, uint8_t* bytes, uint32_t count) {
    RequireDataPhase("stream read", addr);
    const bool accumulate = mode_ == kModeReadEcc;
    if (!accumulate && mode_ != kModeReadPlain)
        emu_.Get<Fatal>().Die("NAND engine: stream read at 0x%08X in mode %u", addr, mode_);
    if (accumulate && streamed_ + count > NecUpd89041NandEcc::kCoveredBytes)
        emu_.Get<Fatal>().Die("NAND engine: mode %u stream read at 0x%08X past %u bytes", mode_, addr,
                              NecUpd89041NandEcc::kCoveredBytes);
    for (uint32_t i = 0; i < count; ++i) {
        bytes[i] = chip_->ReadData();
        if (accumulate) ecc_.FeedByte(bytes[i]);
    }
    if (accumulate) streamed_ += count;
}

void NecUpd89041NandEngine::StreamWriteByte(uint32_t addr, uint8_t value) {
    StreamWrite(addr, &value, 1u);
}

void NecUpd89041NandEngine::StreamWriteHalf(uint32_t addr, uint16_t value) {
    uint8_t bytes[sizeof(value)];
    cerf::le::Put16(bytes, value);
    StreamWrite(addr, bytes, sizeof(value));
}

void NecUpd89041NandEngine::StreamWriteWord(uint32_t addr, uint32_t value) {
    uint8_t bytes[kStreamWordBytes];
    cerf::le::Put32(bytes, value);
    StreamWrite(addr, bytes, kStreamWordBytes);
}

void NecUpd89041NandEngine::StreamWrite(uint32_t addr, const uint8_t* bytes, uint32_t count) {
    RequireDataPhase("stream write", addr);
    const bool accumulate = mode_ == kModeWriteEcc;
    if (!accumulate && mode_ != kModeWritePlain)
        emu_.Get<Fatal>().Die("NAND engine: stream write at 0x%08X in mode %u", addr, mode_);
    if (accumulate && streamed_ + count > NecUpd89041NandEcc::kCoveredBytes)
        emu_.Get<Fatal>().Die("NAND engine: mode %u stream write at 0x%08X past %u bytes", mode_, addr,
                              NecUpd89041NandEcc::kCoveredBytes);
    for (uint32_t i = 0; i < count; ++i) {
        chip_->WriteData(bytes[i]);
        if (accumulate) ecc_.FeedByte(bytes[i]);
    }
    if (accumulate) streamed_ += count;
}

void NecUpd89041NandEngine::SaveState(StateWriter& w) {
    w.Write("reg00", reg00_);
    w.Write("reg08", reg08_);
    w.Write("reg0c", reg0c_);
    w.Write("enable", enable_);
    w.Write("control", control_);
    w.Write("mode", mode_);
    w.Write("streamed", streamed_);
    ecc_.SaveState(w);
    chip_->SaveState(w);
}

void NecUpd89041NandEngine::RestoreState(StateReader& r) {
    r.Read("reg00", reg00_);
    r.Read("reg08", reg08_);
    r.Read("reg0c", reg0c_);
    r.Read("enable", enable_);
    r.Read("control", control_);
    r.Read("mode", mode_);
    r.Read("streamed", streamed_);
    ecc_.RestoreState(r);
    chip_->RestoreState(r);
}

}
