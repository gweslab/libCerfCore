#include "casio_companion_draw_engine.h"

#include <cerfcore/core/byte_order.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/state/state_stream.h>

#include <algorithm>

namespace cerfcore {

namespace {

constexpr uint32_t kOffCmd     = 0x0200u;
constexpr uint32_t kOffColor   = 0x0204u;
constexpr uint32_t kOffWidth   = 0x0208u;
constexpr uint32_t kOffHeight  = 0x020Cu;
constexpr uint32_t kOffDstLo   = 0x0210u;
constexpr uint32_t kOffDstHi   = 0x0214u;
constexpr uint32_t kOffSrcLo   = 0x0218u;
constexpr uint32_t kOffSrcHi   = 0x021Cu;
constexpr uint32_t kOffMonoLo  = 0x0220u;
constexpr uint32_t kOffMonoHi  = 0x0224u;
constexpr uint32_t kOffMonoBit = 0x0228u;
constexpr uint32_t kOffMode    = 0x0230u;
constexpr uint32_t kOffGo      = 0x0234u;

constexpr uint32_t kOpMask       = 0x3u;
constexpr uint32_t kOpFill       = 0x0u;
constexpr uint32_t kOpCopy       = 0x1u;
constexpr uint32_t kOpExpandMono = 0x2u;
constexpr uint32_t kCopyXReverse = 0x400u;
constexpr uint32_t kCopyYReverse = 0x800u;
constexpr uint32_t kCopyFlags    = kCopyXReverse | kCopyYReverse;

constexpr uint32_t kModeCopySource  = 0x10u;
constexpr uint32_t kGoStart         = 1u;
constexpr uint32_t kMonoBitsPerByte = 8u;
constexpr uint32_t kPixelBytes      = 2u;

uint32_t Address(uint32_t lo, uint32_t hi) { return (hi << 16) | (lo & 0xFFFFu); }

}

void CasioCompanionDrawEngine::Init(CerfEmulator& emu, uint8_t* vram, uint32_t vram_bytes) {
    emu_        = &emu;
    vram_       = vram;
    vram_bytes_ = vram_bytes;
}

void CasioCompanionDrawEngine::PowerOn() {
    cmd_ = color_ = width_ = height_ = 0;
    dst_lo_ = dst_hi_ = src_lo_ = src_hi_ = 0;
    mono_lo_ = mono_hi_ = mono_bit_ = 0;
}

CasioCompanionDrawEngine::Access CasioCompanionDrawEngine::Read(uint32_t companion_off, uint32_t& out) const {
    if (!Owns(companion_off)) return Access::kNotMine;
    switch (companion_off) {
        case kOffCmd:
            out = cmd_;
            return Access::kHandled;
        case kOffMode:
        case kOffGo:
            out = 0u;
            return Access::kHandled;
        default: return Access::kRejected;
    }
}

CasioCompanionDrawEngine::Access CasioCompanionDrawEngine::Write(uint32_t companion_off, uint32_t value) {
    if (!Owns(companion_off)) return Access::kNotMine;
    switch (companion_off) {
        case kOffCmd:     cmd_      = value; return Access::kHandled;
        case kOffColor:   color_    = value; return Access::kHandled;
        case kOffWidth:   width_    = value; return Access::kHandled;
        case kOffHeight:  height_   = value; return Access::kHandled;
        case kOffDstLo:   dst_lo_   = value; return Access::kHandled;
        case kOffDstHi:   dst_hi_   = value; return Access::kHandled;
        case kOffSrcLo:   src_lo_   = value; return Access::kHandled;
        case kOffSrcHi:   src_hi_   = value; return Access::kHandled;
        case kOffMonoLo:  mono_lo_  = value; return Access::kHandled;
        case kOffMonoHi:  mono_hi_  = value; return Access::kHandled;
        case kOffMonoBit: mono_bit_ = value; return Access::kHandled;
        case kOffMode:    return (value & ~kModeCopySource) == 0u ? Access::kHandled : Access::kRejected;
        case kOffGo:
            if (value != kGoStart) return Access::kRejected;
            Run();
            return Access::kHandled;
        default: return Access::kRejected;
    }
}

void CasioCompanionDrawEngine::Run() {
    const uint32_t op    = cmd_ & kOpMask;
    const uint32_t flags = cmd_ & kCopyFlags;
    if ((cmd_ & ~(kOpMask | kCopyFlags)) != 0u || (op != kOpCopy && flags != 0u)) {
        emu_->Get<Fatal>().Die("Casio companion draw engine command 0x%X is not modeled", cmd_);
    }
    if (width_ == 0u || height_ == 0u) return;
    const uint32_t dst = Address(dst_lo_, dst_hi_);
    switch (op) {
        case kOpFill:       Fill(dst); return;
        case kOpCopy:       Copy(dst, Address(src_lo_, src_hi_)); return;
        case kOpExpandMono: ExpandMono(dst, Address(mono_lo_, mono_hi_)); return;
        default:
            emu_->Get<Fatal>().Die("Casio companion draw engine command 0x%X is not modeled", cmd_);
    }
}

void CasioCompanionDrawEngine::RequireSpan(uint32_t first, int64_t last, const char* what) const {
    if (last < static_cast<int64_t>(first) || last >= static_cast<int64_t>(vram_bytes_)) {
        emu_->Get<Fatal>().Die("Casio companion draw engine %s 0x%X..0x%llX exceeds VRAM", what, first,
                               static_cast<long long>(last));
    }
}

uint16_t CasioCompanionDrawEngine::Pixel(uint32_t off) const { return cerf::le::U16(vram_, off); }

void CasioCompanionDrawEngine::PutPixel(uint32_t off, uint16_t value) { cerf::le::Put16(vram_ + off, value); }

void CasioCompanionDrawEngine::Fill(uint32_t dst) {
    RequireSpan(dst, static_cast<int64_t>(dst) + int64_t{height_ - 1u} * kStrideBytes + int64_t{width_} * kPixelBytes - 1,
                "fill");
    const uint16_t color = static_cast<uint16_t>(color_);
    for (uint32_t row = 0; row < height_; ++row)
        for (uint32_t col = 0; col < width_; ++col) PutPixel(dst + row * kStrideBytes + col * kPixelBytes, color);
}

void CasioCompanionDrawEngine::Copy(uint32_t dst, uint32_t src) {
    const int64_t x_step = (cmd_ & kCopyXReverse) != 0u ? -int64_t{kPixelBytes} : int64_t{kPixelBytes};
    const int64_t y_step = (cmd_ & kCopyYReverse) != 0u ? -int64_t{kStrideBytes} : int64_t{kStrideBytes};
    const int64_t far    = int64_t{height_ - 1u} * y_step + int64_t{width_ - 1u} * x_step;
    for (const uint32_t start : {dst, src}) {
        const int64_t a = start, b = a + far;
        if (std::min(a, b) < 0) {
            emu_->Get<Fatal>().Die("Casio companion draw engine copy from 0x%X runs below VRAM", start);
        }
        RequireSpan(static_cast<uint32_t>(std::min(a, b)), std::max(a, b) + int64_t{kPixelBytes} - 1, "copy");
    }
    for (uint32_t row = 0; row < height_; ++row) {
        for (uint32_t col = 0; col < width_; ++col) {
            const int64_t step = int64_t{row} * y_step + int64_t{col} * x_step;
            PutPixel(static_cast<uint32_t>(dst + step), Pixel(static_cast<uint32_t>(src + step)));
        }
    }
}

void CasioCompanionDrawEngine::ExpandMono(uint32_t dst, uint32_t src) {
    if (mono_bit_ >= kMonoBitsPerByte) {
        emu_->Get<Fatal>().Die("Casio companion draw engine mono bit phase %u", mono_bit_);
    }
    RequireSpan(dst, static_cast<int64_t>(dst) + int64_t{height_ - 1u} * kStrideBytes + int64_t{width_} * kPixelBytes - 1,
                "expand destination");
    const uint32_t row_bytes = (mono_bit_ + width_ + kMonoBitsPerByte - 1u) / kMonoBitsPerByte;
    RequireSpan(src, static_cast<int64_t>(src) + int64_t{height_ - 1u} * kStrideBytes + row_bytes - 1,
                "expand source");
    const uint16_t color = static_cast<uint16_t>(color_);
    for (uint32_t row = 0; row < height_; ++row) {
        const uint8_t* bits = vram_ + src + row * kStrideBytes;
        for (uint32_t col = 0; col < width_; ++col) {
            const uint32_t bit = mono_bit_ + col;
            if ((bits[bit / kMonoBitsPerByte] & (0x80u >> (bit % kMonoBitsPerByte))) != 0u)
                PutPixel(dst + row * kStrideBytes + col * kPixelBytes, color);
        }
    }
}

void CasioCompanionDrawEngine::SaveState(StateWriter& w) const {
    w.Write("draw_cmd", cmd_);
    w.Write("draw_color", color_);
    w.Write("draw_width", width_);
    w.Write("draw_height", height_);
    w.Write("draw_dst_lo", dst_lo_);
    w.Write("draw_dst_hi", dst_hi_);
    w.Write("draw_src_lo", src_lo_);
    w.Write("draw_src_hi", src_hi_);
    w.Write("draw_mono_lo", mono_lo_);
    w.Write("draw_mono_hi", mono_hi_);
    w.Write("draw_mono_bit", mono_bit_);
}

void CasioCompanionDrawEngine::RestoreState(StateReader& r) {
    r.Read("draw_cmd", cmd_);
    r.Read("draw_color", color_);
    r.Read("draw_width", width_);
    r.Read("draw_height", height_);
    r.Read("draw_dst_lo", dst_lo_);
    r.Read("draw_dst_hi", dst_hi_);
    r.Read("draw_src_lo", src_lo_);
    r.Read("draw_src_hi", src_hi_);
    r.Read("draw_mono_lo", mono_lo_);
    r.Read("draw_mono_hi", mono_hi_);
    r.Read("draw_mono_bit", mono_bit_);
}

}
