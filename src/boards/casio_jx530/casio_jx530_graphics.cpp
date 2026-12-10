#include "casio_jx530_graphics.h"

#include <cerfcore/core/byte_order.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/cpu/emulated_memory.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfcore/state/state_stream.h>
#include "../../core/board_parts.h"
#include "casio_jx530_asic.h"
#include "casio_jx530_lcd_controller_part_id.h"

#include <cstring>

namespace cerfcore {

REGISTER_SERVICE(CasioJx530Graphics);

namespace {

constexpr uint32_t kOffCommand = 0x200u;
constexpr uint32_t kOffSize    = 0x204u;
constexpr uint32_t kOffDst     = 0x208u;
constexpr uint32_t kOffSrc     = 0x20Cu;
constexpr uint32_t kOffStaging = 0x210u;
constexpr uint32_t kOffStart   = 0x21Cu;
constexpr uint32_t kEngineEnd  = 0x220u;

constexpr uint32_t kOffDmaStart = 0xA00u;
constexpr uint32_t kOffDmaMode  = 0xA04u;
constexpr uint32_t kOffDmaLast  = 0xA08u;
constexpr uint32_t kOffDmaSrc   = 0xA0Cu;
constexpr uint32_t kOffDmaDst   = 0xA10u;

constexpr uint32_t kStart          = 1u;
constexpr uint32_t kIdle           = 0u;
constexpr uint32_t kOpMask         = 0xFFFFu;
constexpr uint32_t kOpMaskedFill   = 0x0030u;
constexpr uint32_t kOpFill         = 0x0050u;
constexpr uint32_t kOpCopy         = 0x0060u;
constexpr uint32_t kOpMaskedCopy   = 0x0240u;
constexpr uint32_t kCopyDirections = 0x0C00u;
constexpr uint32_t kColorShift     = 16u;
constexpr uint32_t kRowsShift      = 16u;
constexpr uint32_t kRowsField     = 0xFFFF0000u;
constexpr uint32_t kWidthMask      = 0x01FFu;
constexpr uint32_t kMaskWidthMask  = 0x00FFu;
constexpr uint32_t kMaskBitShift   = 8u;
constexpr uint32_t kMaskBitMask    = 0x7u;
constexpr uint32_t kMaskSizeFields = kRowsField | (kMaskBitMask << kMaskBitShift) | kMaskWidthMask;
constexpr uint32_t kSizeFields     = kRowsField | kWidthMask;
constexpr uint32_t kDmaRowMode     = 129u;

constexpr uint32_t kPitch         = CasioJx530Asic::kPitchBytes;
constexpr uint32_t kPixelBytes    = 2u;
constexpr uint32_t kDmaMaxLast    = kPitch / kPixelBytes - 1u;
constexpr uint32_t kPhysicalMask  = 0x1FFFFFFFu;

}

bool CasioJx530Graphics::ShouldRegister() { return emu_.Get<BoardParts>().Has(PartId::CasioJx530LcdController); }

void CasioJx530Graphics::OnReady() {
    emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind) { Reset(); });
}

bool CasioJx530Graphics::Owns(uint32_t off) {
    return (off >= kOffCommand && off < kEngineEnd) || off == kOffDmaStart || off == kOffDmaMode ||
           off == kOffDmaLast || off == kOffDmaSrc || off == kOffDmaDst;
}

bool CasioJx530Graphics::ReadWord(uint32_t off, uint32_t& value) const {
    if (off != kOffStart && off != kOffDmaStart) return false;
    value = kIdle;
    return true;
}

bool CasioJx530Graphics::WriteWord(uint32_t off, uint32_t value) {
    switch (off) {
    case kOffCommand: command_ = value; return true;
    case kOffSize:    size_    = value; return true;
    case kOffDst:     dst_     = value; return true;
    case kOffSrc:     src_     = value; return true;
    case kOffStaging: staging_ = value; return true;
    case kOffStart:   return value == kStart && RunEngine();
    case kOffDmaMode: dma_mode_ = value; return true;
    case kOffDmaLast: dma_last_ = value; return true;
    case kOffDmaSrc:  dma_src_  = value; return true;
    case kOffDmaDst:  dma_dst_  = value; return true;
    case kOffDmaStart: return value == kStart && RunDma();
    default:          return false;
    }
}

uint8_t* CasioJx530Graphics::Span(uint32_t offset, uint32_t bytes, const char* what) {
    uint8_t* span = emu_.Get<CasioJx530Asic>().MemorySpan(offset, bytes);
    if (span == nullptr) {
        emu_.Get<Fatal>().Die("CasioJx530Graphics: %s span 0x%08X+0x%X is outside chip memory", what, offset, bytes);
    }
    return span;
}

bool CasioJx530Graphics::MaskBit(uint32_t row, uint32_t column, uint32_t first_bit) {
    const uint32_t bit  = first_bit + column;
    const uint8_t  byte = *Span(staging_ + row * kPitch + bit / 8u, 1u, "mask");
    return ((byte >> (7u - bit % 8u)) & 1u) != 0u;
}

bool CasioJx530Graphics::RunEngine() {
    const uint32_t op   = command_ & kOpMask;
    const uint32_t rows = size_ >> kRowsShift;
    const uint16_t color = static_cast<uint16_t>(command_ >> kColorShift);
    if (op == kOpMaskedFill) {
        const uint32_t width = size_ & kMaskWidthMask;
        if (rows == 0u || width == 0u || (size_ & ~kMaskSizeFields) != 0u) return false;
        MaskedFill(rows, width, (size_ >> kMaskBitShift) & kMaskBitMask, color);
        return true;
    }
    const uint32_t width = size_ & kWidthMask;
    if (rows == 0u || width == 0u || (size_ & ~kSizeFields) != 0u) return false;
    if ((op & ~kCopyDirections) == kOpCopy && (command_ >> kColorShift) == 0u) {
        Copy(rows, width);
        return true;
    }
    if (op == kOpFill) {
        Fill(rows, width, color);
        return true;
    }
    if (op == kOpMaskedCopy && (command_ >> kColorShift) == 0u) {
        MaskedCopy(rows, width);
        return true;
    }
    return false;
}

void CasioJx530Graphics::Copy(uint32_t rows, uint32_t width) {
    const uint32_t row_bytes = width * kPixelBytes;
    rect_.resize(static_cast<size_t>(rows) * row_bytes);
    for (uint32_t r = 0; r < rows; ++r) {
        std::memcpy(rect_.data() + static_cast<size_t>(r) * row_bytes, Span(src_ + r * kPitch, row_bytes, "source"),
                    row_bytes);
    }
    for (uint32_t r = 0; r < rows; ++r) {
        std::memcpy(Span(dst_ + r * kPitch, row_bytes, "destination"), rect_.data() + static_cast<size_t>(r) * row_bytes,
                    row_bytes);
    }
}

void CasioJx530Graphics::Fill(uint32_t rows, uint32_t width, uint16_t color) {
    for (uint32_t r = 0; r < rows; ++r) {
        uint8_t* row = Span(dst_ + r * kPitch, width * kPixelBytes, "destination");
        for (uint32_t c = 0; c < width; ++c) cerf::le::Put16(row + c * kPixelBytes, color);
    }
}

void CasioJx530Graphics::MaskedFill(uint32_t rows, uint32_t width, uint32_t first_bit, uint16_t color) {
    for (uint32_t r = 0; r < rows; ++r) {
        uint8_t* row = Span(dst_ + r * kPitch, width * kPixelBytes, "destination");
        for (uint32_t c = 0; c < width; ++c) {
            if (MaskBit(r, c, first_bit)) cerf::le::Put16(row + c * kPixelBytes, color);
        }
    }
}

void CasioJx530Graphics::MaskedCopy(uint32_t rows, uint32_t width) {
    const uint32_t row_bytes = width * kPixelBytes;
    rect_.resize(static_cast<size_t>(rows) * row_bytes);
    for (uint32_t r = 0; r < rows; ++r) {
        std::memcpy(rect_.data() + static_cast<size_t>(r) * row_bytes, Span(src_ + r * kPitch, row_bytes, "source"),
                    row_bytes);
    }
    for (uint32_t r = 0; r < rows; ++r) {
        uint8_t*       row = Span(dst_ + r * kPitch, row_bytes, "destination");
        const uint8_t* src = rect_.data() + static_cast<size_t>(r) * row_bytes;
        for (uint32_t c = 0; c < width; ++c) {
            if (!MaskBit(r, c, 0u)) std::memcpy(row + c * kPixelBytes, src + c * kPixelBytes, kPixelBytes);
        }
    }
}

bool CasioJx530Graphics::RunDma() {
    if (dma_mode_ != kDmaRowMode || dma_last_ > kDmaMaxLast) return false;
    const uint32_t bytes = (dma_last_ + 1u) * kPixelBytes;
    uint8_t*       dst   = Span(dma_dst_, bytes, "DMA destination");
    const uint32_t pa    = dma_src_ & kPhysicalMask;
    if (emu_.Get<EmulatedMemory>().TryCopyOut(pa, dst, bytes) != bytes) {
        emu_.Get<Fatal>().Die("CasioJx530Graphics: DMA source PA 0x%08X+0x%X is not in guest memory", pa, bytes);
    }
    return true;
}

void CasioJx530Graphics::Reset() {
    command_  = 0u;
    size_     = 0u;
    dst_      = 0u;
    src_      = 0u;
    staging_  = 0u;
    dma_mode_ = 0u;
    dma_last_ = 0u;
    dma_src_  = 0u;
    dma_dst_  = 0u;
}

void CasioJx530Graphics::SaveState(StateWriter& w) const {
    w.Write("ge_command", command_);
    w.Write("ge_size", size_);
    w.Write("ge_dst", dst_);
    w.Write("ge_src", src_);
    w.Write("ge_staging", staging_);
    w.Write("dma_mode", dma_mode_);
    w.Write("dma_last", dma_last_);
    w.Write("dma_src", dma_src_);
    w.Write("dma_dst", dma_dst_);
}

void CasioJx530Graphics::RestoreState(StateReader& r) {
    r.Read("ge_command", command_);
    r.Read("ge_size", size_);
    r.Read("ge_dst", dst_);
    r.Read("ge_src", src_);
    r.Read("ge_staging", staging_);
    r.Read("dma_mode", dma_mode_);
    r.Read("dma_last", dma_last_);
    r.Read("dma_src", dma_src_);
    r.Read("dma_dst", dma_dst_);
}

}
