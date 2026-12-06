#include <cerfcore/peripherals/peripheral_base.h>

#include <cerfcore/boards/board_context.h>
#include "pxa270_id.h"
#include <cerfcore/core/cerf_emulator.h>
#include "../../peripherals/mmc/mmc_card.h"
#include "../../peripherals/mmc/mmc_slots.h"
#include "../../peripherals/peripheral_dispatcher.h"
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/state_stream.h>
#include "../irq_controller.h"

#include <algorithm>
#include <array>
#include <cstdint>

namespace cerfcore {

namespace {

/* Intel PXA27x Developer's Manual 280000-001 Table 15-28 (page 15-44) "MMC
   Controller Register Summary": "0x4110_0000 MMC_STRPCL" .. "0x4110_004C
   MMC_BLKS_REM". */
class Pxa27xMmc : public Peripheral {
public:
    using Peripheral::Peripheral;

    bool ShouldRegister() override {
        auto* bd = emu_.TryGet<BoardContext>();
        return bd && bd->GetSocId() == SocId::Pxa270;
    }
    void OnReady() override {
        ResetRegisters();
        emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind) {
            ResetRegisters();
            UpdateIrq();
        });
        emu_.Get<PeripheralDispatcher>().Register(this);
    }

    uint32_t MmioBase() const override { return 0x41100000u; }
    uint32_t MmioSize() const override { return 0x00000050u; }

    uint32_t ReadWord (uint32_t addr) override;
    void     WriteWord(uint32_t addr, uint32_t value) override;
    uint8_t  ReadByte (uint32_t addr) override;
    uint16_t ReadHalf (uint32_t addr) override;
    void     WriteByte(uint32_t addr, uint8_t value) override;
    void     WriteHalf(uint32_t addr, uint16_t value) override;

    void SaveState(StateWriter& w) override;
    void RestoreState(StateReader& r) override;
    void PostRestore() override {
        UpdateIrq();
        if (auto* card = emu_.Get<MmcSlots>().Card(0)) card->PostRestore();
    }

private:
    /* Table 15-8 (page 15-29): "13 R END_CMD_RES", "12 R PRG_DONE", "11 R
       DATA_TRAN_DONE", "8 R CLK_EN", "5 R RES_CRC_ERR", "1 R TIME_OUT_RES". */
    static constexpr uint32_t kStatClkEn        = 0x00000100u;
    static constexpr uint32_t kStatEndCmdRes    = 0x00002000u;
    static constexpr uint32_t kStatPrgDone      = 0x00001000u;
    static constexpr uint32_t kStatDataTranDone = 0x00000800u;
    static constexpr uint32_t kStatResCrcErr    = 0x00000020u;
    static constexpr uint32_t kStatTimeOutRes   = 0x00000002u;
    static constexpr uint32_t kStatTimeOutRead  = 0x00000001u;

    /* Table 15-19 (pages 15-37..15-39): "31:13 reserved", "9 R RES_ERR", "4 R
       CLK_IS_OFF", "2 R END_CMD_RES", "1 R PRG_DONE", "0 R DATA_TRAN_DONE". */
    static constexpr uint32_t kIRegEndCmdRes    = 0x00000004u;
    static constexpr uint32_t kIRegPrgDone      = 0x00000002u;
    static constexpr uint32_t kIRegDataTranDone = 0x00000001u;
    static constexpr uint32_t kIRegClkIsOff     = 0x00000010u;
    static constexpr uint32_t kIRegRxRequest    = 0x00000020u;
    static constexpr uint32_t kIRegTxRequest    = 0x00000040u;
    static constexpr uint32_t kIRegDataErr      = 0x00000100u;
    static constexpr uint32_t kIRegResErr       = 0x00000200u;
    static constexpr uint32_t kIRegMask         = 0x00001FFFu;

    /* Table 15-7 (page 15-28): "1 R/W STRT_CLK", "0 R/W STOP_CLK". */
    static constexpr uint32_t kStrpclStrtClk = 0x00000002u;
    static constexpr uint32_t kStrpclStopClk = 0x00000001u;

    /* Table 15-11 (page 15-32): "31:14 reserved", "9 reserved", "10 R/W
       STOP_TRAN". */
    static constexpr uint32_t kCmdatRw       = 0x00003DFFu;
    static constexpr uint32_t kCmdatStopTran = 0x00000400u;
    static constexpr uint32_t kCmdatResponseType = 0x3u;
    static constexpr uint32_t kResponseR2 = 2u;
    static constexpr uint32_t kResponseR3 = 3u;
    static constexpr uint32_t kCmdatData = 1u << 2u;
    static constexpr uint32_t kCmdatWrite = 1u << 3u;
    static constexpr uint32_t kCmdatBusy = 1u << 5u;
    static constexpr uint32_t kCmdatDma = 1u << 7u;
    static constexpr uint32_t kFifoBurstBytes = 32u;

    static constexpr uint32_t kClkrtRw   = 0x00000007u; /* Table 15-9  (page 15-30): "2:0 R/W CLK_RATE". */
    static constexpr uint32_t kSpiRw     = 0x0000000Fu; /* Table 15-10 (page 15-31): "31:4 reserved". */
    static constexpr uint32_t kRestoRw   = 0x0000007Fu; /* Table 15-13 (page 15-33): "6:0 R/W RES_TO". */
    static constexpr uint32_t kRdtoRw    = 0x0000FFFFu; /* Table 15-14 (page 15-33): "15:0 R/W READ_TO". */
    static constexpr uint32_t kBlklenRw  = 0x00000FFFu; /* Table 15-15 (page 15-34): "11:0 R/W BLK_LEN". */
    static constexpr uint32_t kNumblkRw  = 0x0000FFFFu; /* Table 15-16 (page 15-34): "15:0 R/W NUM_BLK". */
    static constexpr uint32_t kCmdRw     = 0x0000003Fu; /* Table 15-20 (page 15-40): "5:0 R/W CMD_INDX". */
    static constexpr uint32_t kArgRw     = 0x0000FFFFu; /* Tables 15-21, 15-22 (pages 15-40, 15-41): "15:0 R/W". */
    static constexpr uint32_t kRdwaitEn  = 0x00000001u; /* Table 15-26 (page 15-43): "0 R/W RD_WAIT_EN". */
    static constexpr uint32_t kBlksRemRw = 0x0000FFFFu; /* Table 15-27 (page 15-43): "15:0 R/W BLKS_REM". */

    /* Table 15-20 (page 15-40): "6 R reserved, read-only, always 1.
       Transmission bit in command sequence and cannot be changed." */
    static constexpr uint32_t kCmdTransmissionBit = 0x00000040u;

    /* Section 15.9.5 (page 15-31): "Writing the MMC_CMDAT register clears the
       MMC_STAT register and clears the FIFOs unless the STOP_TRAN bit is being
       written to a 1 or the command is SDIO CMD52." */
    static constexpr uint32_t kCmdIndexSdio52 = 52u;

    /* Table 25-3 (page 25-7) "ICPR Bit Definitions": "23 R MMC". */
    static constexpr int kIntcMmc = 23;

    uint32_t Stat() const;
    uint32_t IReg() const;
    void     ArmCommandSequence(uint32_t cmdat);
    void     RunCommandSequence();
    void     UpdateIrq();
    void     LoadResponse(const uint32_t words[4], uint32_t type);
    uint16_t PopResponse();
    uint32_t ReadFifo(uint32_t width);
    void     WriteFifo(uint32_t value, uint32_t width);
    void     DataTimeout();
    void     StopTransfer();

    /* Section 15.9.2 (page 15-28): "The register is cleared at the beginning of
       every command sequence." */
    uint32_t stat_events_ = 0u;
    bool     clk_on_      = false;
    /* sdhc_pxa27x_b2.dll FUN_022736a4 reaches MMC_CMDAT at 0x0227396C while
       MMCLK is stopped, MMC_STRPCL at 0x022739C0, MMC_STAT at 0x022739D0. The
       CMDAT pointer at 0x01DD9350 is set in FUN_02273b54 and dereferenced
       nowhere else in the module. */
    bool     cmd_armed_   = false;
    /* Table 15-19 (page 15-38): "1 = MMCLK has been turned off, due to stop bit
       in STRP_CLK register. Cleared by the MMC_STAT[CLK_EN] bit when the clock
       is started." */
    bool     clk_is_off_  = false;

    uint32_t clkrt_    = 0u;
    uint32_t spi_      = 0u;
    uint32_t cmdat_    = 0u;
    uint32_t resto_    = 0u;
    uint32_t rdto_     = 0u;
    uint32_t blklen_   = 0u;
    uint32_t numblk_   = 0u;
    uint32_t i_mask_   = 0u;
    uint32_t cmd_      = 0u;
    uint32_t argh_     = 0u;
    uint32_t argl_     = 0u;
    uint32_t rdwait_   = 0u;
    uint32_t blks_rem_ = 0u;
    std::array<uint16_t, 8> response_{};
    uint32_t response_index_ = 0u;
    uint32_t blocks_left_ = 0u;
    uint32_t data_offset_ = 0u;
    std::array<uint8_t, kBlklenRw> tx_block_{};

    void ResetRegisters() {
        stat_events_ = 0u;
        clk_on_      = false;
        cmd_armed_   = false;
        clk_is_off_  = false;
        clkrt_    = 0u;
        spi_      = 0u;
        cmdat_    = 0x00000080u;
        resto_    = 0x00000040u;
        rdto_     = 0x0000FFFFu;
        blklen_   = 0u;
        numblk_   = 0u;
        i_mask_   = 0x00001FFFu;
        cmd_      = 0u;
        argh_     = 0u;
        argl_     = 0u;
        rdwait_   = 0u;
        blks_rem_ = 0u;
        response_.fill(0);
        response_index_ = 0u;
        blocks_left_ = 0u;
        data_offset_ = 0u;
    }
};

/* Table 15-28 (page 15-44). */
enum : uint32_t {
    kOffStrpcl  = 0x00, kOffStat   = 0x04, kOffClkrt  = 0x08, kOffSpi     = 0x0C,
    kOffCmdat   = 0x10, kOffResto  = 0x14, kOffRdto   = 0x18, kOffBlklen  = 0x1C,
    kOffNumblk  = 0x20, kOffPrtbuf = 0x24, kOffIMask  = 0x28, kOffIReg    = 0x2C,
    kOffCmd     = 0x30, kOffArgh   = 0x34, kOffArgl   = 0x38, kOffRes     = 0x3C,
    kOffRxfifo  = 0x40, kOffTxfifo = 0x44, kOffRdwait = 0x48, kOffBlksRem = 0x4C,
    kOffEnd     = 0x50,
};

uint32_t Pxa27xMmc::Stat() const {
    uint32_t stat = stat_events_ | (clk_on_ ? kStatClkEn : 0u);
    if (blocks_left_ == 1u && (cmdat_ & kCmdatWrite) == 0u && data_offset_ < blklen_ &&
        blklen_ - data_offset_ <= kFifoBurstBytes)
        stat |= kStatDataTranDone;
    return stat;
}

/* Table 15-19 (page 15-39): "Cleared by the MMC_STAT[END_CMD_RES] bit",
   "Cleared by the MMC_STAT[PRG_DONE] bit", "Cleared by the
   MMC_STAT[DATA_TRAN_DONE] bit". Section 15.9.12 (page 15-37): "If RES_ERR or
   DAT_ERR occurs, the type of error is in the MMC_STAT register." */
uint32_t Pxa27xMmc::IReg() const {
    uint32_t v = 0u;
    if (stat_events_ & kStatEndCmdRes)                     v |= kIRegEndCmdRes;
    if (stat_events_ & kStatPrgDone)                       v |= kIRegPrgDone;
    if (Stat() & kStatDataTranDone)                         v |= kIRegDataTranDone;
    if (stat_events_ & (kStatResCrcErr | kStatTimeOutRes)) v |= kIRegResErr;
    if (stat_events_ & kStatTimeOutRead)                    v |= kIRegDataErr;
    if (blocks_left_ && clk_on_ && data_offset_ % kFifoBurstBytes == 0u)
        v |= (cmdat_ & kCmdatWrite) ? kIRegTxRequest : kIRegRxRequest;
    if (clk_is_off_)                                       v |= kIRegClkIsOff;
    return v;
}

void Pxa27xMmc::ArmCommandSequence(uint32_t cmdat) {
    if (cmdat & kCmdatStopTran) {
        StopTransfer();
        return;
    }
    if (cmd_ != kCmdIndexSdio52)
        stat_events_ = 0u;
    response_.fill(0);
    response_index_ = 0u;
    if (blocks_left_) StopTransfer();
    cmd_armed_ = true;
    if (clk_on_)
        RunCommandSequence();
}

void Pxa27xMmc::RunCommandSequence() {
    cmd_armed_ = false;
    stat_events_ |= kStatEndCmdRes;
    uint32_t words[4] = {};
    auto* card = emu_.Get<MmcSlots>().Card(0);
    const MmcCommandResult result = card
        ? card->Command(static_cast<uint8_t>(cmd_), (argh_ << 16u) | argl_, words)
        : MmcCommandResult::NoResponse;
    const uint32_t type = cmdat_ & kCmdatResponseType;
    if (type == 0u) return;
    const auto expected = type == kResponseR2 ? MmcCommandResult::Long : MmcCommandResult::Short;
    if (result != expected) {
        stat_events_ |= kStatTimeOutRes;
        return;
    }
    LoadResponse(words, type);
    if ((cmdat_ & kCmdatData) == 0u) {
        if (cmdat_ & kCmdatBusy) stat_events_ |= kStatPrgDone;
        return;
    }
    blocks_left_ = numblk_;
    if (blocks_left_ == 0u || blklen_ == 0u || (cmdat_ & kCmdatDma) ||
        ((cmdat_ & kCmdatWrite) == 0u && card->ReadData().size() != blklen_))
        DataTimeout();
}

void Pxa27xMmc::LoadResponse(const uint32_t words[4], uint32_t type) {
    if (type == kResponseR2) {
        uint16_t previous = 0x3Fu;
        for (size_t i = 0; i < 4u; ++i) {
            const uint32_t word = words[i];
            response_[2u * i]     = static_cast<uint16_t>((previous << 8u) | (word >> 24u));
            response_[2u * i + 1] = static_cast<uint16_t>(word >> 8u);
            previous = static_cast<uint8_t>(word);
        }
        return;
    }
    const uint32_t header = type == kResponseR3 ? 0x3Fu : cmd_;
    response_[0] = static_cast<uint16_t>((header << 8u) | (words[0] >> 24u));
    response_[1] = static_cast<uint16_t>(words[0] >> 8u);
    response_[2] = static_cast<uint16_t>(words[0] << 8u);
}

uint16_t Pxa27xMmc::PopResponse() {
    if (response_index_ >= response_.size()) return 0u;
    return response_[response_index_++];
}

void Pxa27xMmc::DataTimeout() {
    stat_events_ &= ~kStatDataTranDone;
    stat_events_ |= kStatTimeOutRead;
    StopTransfer();
}

void Pxa27xMmc::StopTransfer() {
    blks_rem_ = blocks_left_;
    blocks_left_ = 0u;
    data_offset_ = 0u;
}

uint32_t Pxa27xMmc::ReadFifo(uint32_t width) {
    if (!clk_on_ || blocks_left_ == 0u || (cmdat_ & kCmdatWrite)) return 0u;
    auto* card = emu_.Get<MmcSlots>().Card(0);
    if (!card || data_offset_ >= blklen_ || card->ReadData().size() != blklen_) {
        DataTimeout();
        UpdateIrq();
        return 0u;
    }
    uint32_t word = 0u;
    const uint32_t bytes = std::min(width, blklen_ - data_offset_);
    for (uint32_t i = 0; i < bytes; ++i)
        word |= uint32_t(card->ReadData()[data_offset_++]) << (i * 8u);
    if (data_offset_ == blklen_) {
        data_offset_ = 0u;
        if (--blocks_left_) {
            card->NextBlock();
        } else {
            card->EndDataPhase();
            stat_events_ |= kStatDataTranDone;
        }
    }
    UpdateIrq();
    return word;
}

void Pxa27xMmc::WriteFifo(uint32_t value, uint32_t width) {
    if (!clk_on_ || blocks_left_ == 0u || (cmdat_ & kCmdatWrite) == 0u) return;
    auto* card = emu_.Get<MmcSlots>().Card(0);
    if (!card || data_offset_ >= blklen_) {
        DataTimeout();
    } else {
        const uint32_t bytes = std::min(width, blklen_ - data_offset_);
        for (uint32_t i = 0; i < bytes; ++i)
            tx_block_[data_offset_++] = static_cast<uint8_t>(value >> (i * 8u));
        if (data_offset_ == blklen_) {
            card->ReceiveBlock(tx_block_.data(), blklen_);
            data_offset_ = 0u;
            if (--blocks_left_ == 0u) stat_events_ |= kStatDataTranDone | kStatPrgDone;
        }
    }
    UpdateIrq();
}

uint8_t Pxa27xMmc::ReadByte(uint32_t addr) {
    if (addr == MmioBase() + kOffRxfifo) return static_cast<uint8_t>(ReadFifo(1u));
    return Peripheral::ReadByte(addr);
}

uint16_t Pxa27xMmc::ReadHalf(uint32_t addr) {
    if (addr == MmioBase() + kOffRxfifo) return static_cast<uint16_t>(ReadFifo(2u));
    if (addr == MmioBase() + kOffRes) return PopResponse();
    return Peripheral::ReadHalf(addr);
}

void Pxa27xMmc::WriteByte(uint32_t addr, uint8_t value) {
    if (addr == MmioBase() + kOffTxfifo) WriteFifo(value, 1u);
    else Peripheral::WriteByte(addr, value);
}

void Pxa27xMmc::WriteHalf(uint32_t addr, uint16_t value) {
    if (addr == MmioBase() + kOffTxfifo) WriteFifo(value, 2u);
    else Peripheral::WriteHalf(addr, value);
}

/* Section 15.9.11 (page 15-35): "The MMC_I_MASK register masks off the various
   interrupts. To mask an interrupt, set its bit." */
void Pxa27xMmc::UpdateIrq() {
    const bool active = (IReg() & ~i_mask_ & kIRegMask) != 0u;
    auto& intc = emu_.Get<IrqController>();
    if (active) intc.AssertIrq  (kIntcMmc);
    else        intc.DeAssertIrq(kIntcMmc);
}

uint32_t Pxa27xMmc::ReadWord(uint32_t addr) {
    const uint32_t off = addr - MmioBase();
    if (off >= kOffEnd || (off & 0x3u) != 0u)
        HaltUnsupportedAccess("ReadWord", addr, 0);
    switch (off) {
        /* Section 15.9.1 (page 15-28): "The register is cleared after the clock
           is started or stopped." */
        case kOffStrpcl:  return 0u;
        case kOffStat:    return Stat();
        case kOffClkrt:   return clkrt_;
        case kOffSpi:     return spi_;
        case kOffCmdat:   return cmdat_;
        case kOffResto:   return resto_;
        case kOffRdto:    return rdto_;
        case kOffBlklen:  return blklen_;
        case kOffNumblk:  return numblk_;
        /* Section 15.9.10 (page 15-35): "This register is cleared by the MMC/
           SD/SDIO controller after the FIFOs have swapped." */
        case kOffPrtbuf:  return 0u;
        case kOffIMask:   return i_mask_;
        case kOffIReg:    return IReg();
        case kOffCmd:     return cmd_ | kCmdTransmissionBit;
        case kOffArgh:    return argh_;
        case kOffArgl:    return argl_;
        /* Table 15-23 (page 15-41): Reset 15:0 = 0. Table 15-24 (page 15-42):
           Reset 7:0 = 0. */
        case kOffRes:     return PopResponse();
        case kOffRxfifo:  return ReadFifo(4u);
        /* Section 15.9.18 (page 15-42): "This is a write-only register." */
        case kOffTxfifo:  return 0u;
        /* Section 15.9.19 (page 15-42): "The RD_WAIT_STRT bit is cleared by the
           controller after the read data transfer has restarted." */
        case kOffRdwait:  return rdwait_;
        case kOffBlksRem: return blks_rem_;
    }
    HaltUnsupportedAccess("ReadWord", addr, 0);
}

void Pxa27xMmc::WriteWord(uint32_t addr, uint32_t value) {
    const uint32_t off = addr - MmioBase();
    if (off >= kOffEnd || (off & 0x3u) != 0u)
        HaltUnsupportedAccess("WriteWord", addr, value);
    switch (off) {
        /* Table 15-7 (page 15-28): "1 = Starts the MMCLK and then the bit is
           automatically cleared", "1 = Stops the MMCLK and then the bit is
           automatically cleared". */
        case kOffStrpcl:
            if (value & kStrpclStopClk) { clk_on_ = false; clk_is_off_ = true;  }
            if (value & kStrpclStrtClk) { clk_on_ = true;  clk_is_off_ = false; }
            if (clk_on_ && cmd_armed_)
                RunCommandSequence();
            UpdateIrq();
            return;
        /* Section 15.9.2 (page 15-28): "This is a read-only register." */
        case kOffStat:    return;
        case kOffClkrt:   clkrt_  = value & kClkrtRw;  return;
        case kOffSpi:     spi_    = value & kSpiRw;    return;
        case kOffCmdat:
            cmdat_ = value & kCmdatRw;
            ArmCommandSequence(cmdat_);
            UpdateIrq();
            return;
        case kOffResto:   resto_  = value & kRestoRw;  return;
        case kOffRdto:    rdto_   = value & kRdtoRw;   return;
        case kOffBlklen:  blklen_ = value & kBlklenRw; return;
        case kOffNumblk:  numblk_ = value & kNumblkRw; return;
        case kOffPrtbuf:  return;
        case kOffIMask:   i_mask_ = value & kIRegMask; UpdateIrq(); return;
        /* Section 15.9.12 (page 15-37): "This is a read-only register." */
        case kOffIReg:    return;
        case kOffCmd:     cmd_    = value & kCmdRw;    return;
        case kOffArgh:    argh_   = value & kArgRw;    return;
        case kOffArgl:    argl_   = value & kArgRw;    return;
        case kOffRes:     return;
        case kOffRxfifo:  return;
        case kOffTxfifo:  WriteFifo(value, 4u); return;
        /* Section 15.9.19 (page 15-42): "The RD_WAIT_STRT bit is cleared by the
           controller after the read data transfer has restarted." */
        case kOffRdwait:  rdwait_   = value & kRdwaitEn;  return;
        case kOffBlksRem: blks_rem_ = value & kBlksRemRw; return;
    }
    HaltUnsupportedAccess("WriteWord", addr, value);
}

void Pxa27xMmc::SaveState(StateWriter& w) {
    w.Write("stat_events", stat_events_); w.Write("clk_on", clk_on_); w.Write("cmd_armed", cmd_armed_); w.Write("clk_is_off", clk_is_off_);
    w.Write("clkrt", clkrt_);  w.Write("spi", spi_);     w.Write("cmdat", cmdat_);  w.Write("resto", resto_);
    w.Write("rdto", rdto_);   w.Write("blklen", blklen_);  w.Write("numblk", numblk_); w.Write("i_mask", i_mask_);
    w.Write("cmd", cmd_);    w.Write("argh", argh_);    w.Write("argl", argl_);   w.Write("rdwait", rdwait_);
    w.Write("blks_rem", blks_rem_);
    w.Write("response", response_); w.Write("response_index", response_index_);
    w.Write("blocks_left", blocks_left_); w.Write("data_offset", data_offset_);
    w.Write("tx_block", tx_block_);
    if (auto* card = emu_.Get<MmcSlots>().Card(0)) card->SaveState(w);
}

void Pxa27xMmc::RestoreState(StateReader& r) {
    r.Read("stat_events", stat_events_); r.Read("clk_on", clk_on_); r.Read("cmd_armed", cmd_armed_); r.Read("clk_is_off", clk_is_off_);
    r.Read("clkrt", clkrt_);  r.Read("spi", spi_);     r.Read("cmdat", cmdat_);  r.Read("resto", resto_);
    r.Read("rdto", rdto_);   r.Read("blklen", blklen_);  r.Read("numblk", numblk_); r.Read("i_mask", i_mask_);
    r.Read("cmd", cmd_);    r.Read("argh", argh_);    r.Read("argl", argl_);   r.Read("rdwait", rdwait_);
    r.Read("blks_rem", blks_rem_);
    response_.fill(0);
    response_index_ = 0;
    blocks_left_ = 0;
    data_offset_ = 0;
    tx_block_.fill(0);
    if (r.Remaining() != 0u) {
        r.Read("response", response_); r.Read("response_index", response_index_);
        r.Read("blocks_left", blocks_left_); r.Read("data_offset", data_offset_);
        r.Read("tx_block", tx_block_);
        if (response_index_ > response_.size() || blklen_ > kBlklenRw || data_offset_ > blklen_)
            r.Reject("Pxa27xMmc response index %u or block offset %u of %u out of range",
                     response_index_, data_offset_, blklen_);
    }
    if (r.Remaining() != 0u) {
        auto* card = emu_.Get<MmcSlots>().Card(0);
        if (!card) r.Reject("Pxa27xMmc has card state but no card service");
        card->RestoreState(r);
    }
}

}

REGISTER_SERVICE(Pxa27xMmc);

}
