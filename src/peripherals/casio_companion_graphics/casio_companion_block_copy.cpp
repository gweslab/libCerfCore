#include "casio_companion_block_copy.h"

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/cpu/emulated_memory.h>
#include <cerfcore/state/state_stream.h>
#include <cerfengine/mips/mips_mmu.h>

#include <cstring>

namespace cerfcore {

namespace {

constexpr uint32_t kOffGo  = 0x0A00u;
constexpr uint32_t kOffOp  = 0x0A04u;
constexpr uint32_t kOffLen = 0x0A08u;
constexpr uint32_t kOffSrc = 0x0A10u;
constexpr uint32_t kOffDst = 0x0A14u;

constexpr uint32_t kOpCopy    = 0x81u;
constexpr uint32_t kGoStart   = 1u;
constexpr uint32_t kWordBytes = 4u;

}

void CasioCompanionBlockCopy::Init(CerfEmulator& emu, uint8_t* vram, uint32_t vram_bytes) {
    emu_        = &emu;
    vram_       = vram;
    vram_bytes_ = vram_bytes;
}

void CasioCompanionBlockCopy::PowerOn() { op_ = len_words_ = src_ = dst_ = 0; }

CasioCompanionBlockCopy::Access CasioCompanionBlockCopy::Read(uint32_t companion_off, uint32_t& out) const {
    if (!Owns(companion_off)) return Access::kNotMine;
    if (companion_off != kOffGo) return Access::kRejected;
    out = 0u;
    return Access::kHandled;
}

CasioCompanionBlockCopy::Access CasioCompanionBlockCopy::Write(uint32_t companion_off, uint32_t value) {
    if (!Owns(companion_off)) return Access::kNotMine;
    switch (companion_off) {
        case kOffOp:  op_        = value; return Access::kHandled;
        case kOffLen: len_words_ = value; return Access::kHandled;
        case kOffSrc: src_       = value; return Access::kHandled;
        case kOffDst: dst_       = value; return Access::kHandled;
        case kOffGo:
            if (value != kGoStart) return Access::kRejected;
            Run();
            return Access::kHandled;
        default: return Access::kRejected;
    }
}

void CasioCompanionBlockCopy::Run() {
    if (op_ != kOpCopy) emu_->Get<Fatal>().Die("Casio companion block copy opcode 0x%X is not modeled", op_);
    const uint64_t bytes = uint64_t{len_words_} * kWordBytes;
    if (bytes == 0u) return;
    if (uint64_t{dst_} + bytes > vram_bytes_) {
        emu_->Get<Fatal>().Die("Casio companion block copy dst=0x%X len=%llu exceeds VRAM", dst_,
                               static_cast<unsigned long long>(bytes));
    }
    const uint32_t src_pa = cerfengine::MipsSeg::UnmappedPa(src_);
    EmulatedMemory& memory = emu_->Get<EmulatedMemory>();
    if (!memory.CanCopyRange(src_pa, static_cast<uint32_t>(bytes), false)) {
        emu_->Get<Fatal>().Die("Casio companion block copy src=0x%X len=%llu is not one readable buffer", src_,
                               static_cast<unsigned long long>(bytes));
    }
    memory.CopyOut(src_pa, vram_ + dst_, static_cast<uint32_t>(bytes));
}

void CasioCompanionBlockCopy::SaveState(StateWriter& w) const {
    w.Write("blit_op", op_);
    w.Write("blit_len_words", len_words_);
    w.Write("blit_src", src_);
    w.Write("blit_dst", dst_);
}

void CasioCompanionBlockCopy::RestoreState(StateReader& r) {
    r.Read("blit_op", op_);
    r.Read("blit_len_words", len_words_);
    r.Read("blit_src", src_);
    r.Read("blit_dst", dst_);
}

}
