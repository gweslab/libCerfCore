#include "../../peripherals/uart16550/uart16550.h"

#include "casio_j740_family_id.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/state/state_stream.h>

#include <cstdint>

namespace cerfcore {

namespace {

constexpr uint32_t kBase         = 0x0A00D7F8u;
constexpr uint32_t kSize         = 0x8u;
constexpr uint32_t kOffIndex     = 0x0u;
constexpr uint32_t kOffId        = 0x2u;
constexpr uint32_t kOffData      = 0x4u;
constexpr uint32_t kOffParallelStatus = 0x6u;
constexpr uint16_t kBoardId      = 0xF137u;
constexpr uint16_t kParallelNoHost    = 0x0000u;
constexpr uint16_t kIndexParallelData    = 0x0120u;
constexpr uint16_t kIndexParallelControl = 0x0122u;
constexpr uint16_t kParallelDataMask     = 0x00FFu;
constexpr uint16_t kParallelProbeControl = 0x3330u;
constexpr uint16_t kParallelStrobe       = 0x1100u;
constexpr uint16_t kParallelHostInputs   = 0x1002u;
constexpr uint32_t kIndexStep    = 2u;
constexpr uint32_t kCoreRegs     = 8u;
constexpr uint32_t kNoClockSourceHz = 0u;

class CasioJ740DebugBoard : public Uart16550 {
public:
    explicit CasioJ740DebugBoard(CerfEmulator& emu) : Uart16550(emu, Config{}, Clock{kNoClockSourceHz, 1u}) {}

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::CasioJ740;
    }

    uint32_t MmioBase() const override { return kBase; }
    uint32_t MmioSize() const override { return kSize; }

    uint16_t ReadHalf(uint32_t addr) override {
        switch (addr - kBase) {
            case kOffId:             return kBoardId;
            case kOffData:
                if (index_ == kIndexParallelControl)
                    return static_cast<uint16_t>(parallel_control_ & ~kParallelHostInputs);
                return ReadReg8(CoreIndex(addr));
            case kOffParallelStatus: return kParallelNoHost;
            default:       HaltUnsupportedAccess("debug board ReadHalf", addr, 0);
        }
    }

    void WriteHalf(uint32_t addr, uint16_t value) override {
        switch (addr - kBase) {
            case kOffIndex:
                index_ = value;
                return;
            case kOffData:
                if (ParallelPortWrite(value)) return;
                WriteReg8(CoreIndex(addr), static_cast<uint8_t>(value));
                return;
            default: HaltUnsupportedAccess("debug board WriteHalf", addr, value);
        }
    }

    uint32_t ReadWord(uint32_t addr) override { HaltUnsupportedAccess("debug board ReadWord", addr, 0); }
    void WriteWord(uint32_t addr, uint32_t value) override {
        HaltUnsupportedAccess("debug board WriteWord", addr, value);
    }
    uint8_t ReadByte(uint32_t addr) override { HaltUnsupportedAccess("debug board ReadByte", addr, 0); }
    void    WriteByte(uint32_t addr, uint8_t value) override {
        HaltUnsupportedAccess("debug board WriteByte", addr, value);
    }

    void SaveState(StateWriter& w) override {
        Uart16550::SaveState(w);
        w.Write("index", index_);
        w.Write("parallel_control", parallel_control_);
    }

    void RestoreState(StateReader& r) override {
        Uart16550::RestoreState(r);
        r.Read("index", index_);
        r.Read("parallel_control", parallel_control_);
    }

protected:
    uint32_t    RegStride() const override { return kIndexStep; }
    const char* Name() const override { return "DEBUG BOARD"; }

    void SetInterruptLine(bool pending) override {
        if (pending) emu_.Get<Fatal>().Die("debug board UART raised an interrupt; no interrupt routing modeled");
    }

    void OnLineReset(ResetLineKind kind) override {
        if (kind == ResetLineKind::Rtc) index_ = parallel_control_ = 0;
        Uart16550::OnLineReset(kind);
    }

private:
    bool ParallelPortWrite(uint16_t value) {
        if (index_ == kIndexParallelControl) {
            if (value != kParallelProbeControl && value != kParallelStrobe) return false;
            parallel_control_ = value;
            return true;
        }
        if (index_ == kIndexParallelData) return (value & ~kParallelDataMask) == 0u;
        return false;
    }

    uint32_t CoreIndex(uint32_t addr) {
        if (index_ % kIndexStep != 0u || index_ / kIndexStep >= kCoreRegs)
            HaltUnsupportedAccess("debug board register index", addr, index_);
        return index_ / kIndexStep;
    }

    uint16_t index_            = 0;
    uint16_t parallel_control_ = 0;
};

}

REGISTER_SERVICE(CasioJ740DebugBoard);

}
