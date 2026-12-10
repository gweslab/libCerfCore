#include "marvell_cf8381_boot.h"

#include <cerfcore/state/state_stream.h>

namespace cerfcore {
namespace {

constexpr uint16_t kHeaderBytes = 16u;
constexpr uint16_t kHelperBlockBytes = 256u;
constexpr uint16_t kMaxBlockBytes = 2048u;
constexpr uint32_t kLoadData = 1u;
constexpr uint32_t kEndImage = 4u;

uint32_t ReadLe32(std::span<const uint8_t> bytes, size_t offset) {
    return uint32_t(bytes[offset]) | (uint32_t(bytes[offset + 1]) << 8u) |
           (uint32_t(bytes[offset + 2]) << 16u) | (uint32_t(bytes[offset + 3]) << 24u);
}

}

void MarvellCf8381Boot::AcceptBlock(uint16_t declared_size, std::span<const uint8_t> bytes) {
    switch (phase_) {
    case Phase::Rom:
        if (declared_size != bytes.size() || declared_size > kHelperBlockBytes) {
            phase_ = Phase::Failed;
        } else if (!bytes.empty()) {
            received_helper_ = true;
        } else if (received_helper_) {
            phase_ = Phase::Header;
        }
        break;
    case Phase::Header:
    case Phase::Data: {
        const auto requested = RequestedBytes();
        if (bytes.size() != requested || (declared_size != requested && declared_size != requested + 1u)) {
            phase_ = Phase::Failed;
            break;
        }
        if (phase_ == Phase::Data) {
            remaining_ = static_cast<uint16_t>(remaining_ - requested);
            if (remaining_ == 0u) {
                received_main_ = true;
                phase_ = Phase::Header;
            }
            break;
        }
        const auto kind = ReadLe32(bytes, 0);
        const auto length = ReadLe32(bytes, 8);
        if (kind == kLoadData && length != 0u && length <= UINT16_MAX && (length & 1u) == 0u) {
            remaining_ = static_cast<uint16_t>(length);
            phase_ = Phase::Data;
        } else if (kind == kEndImage && length == 0u && received_main_) {
            phase_ = Phase::Running;
        } else {
            phase_ = Phase::Failed;
        }
        break;
    }
    case Phase::Running:
    case Phase::Failed:
        break;
    }
}

uint16_t MarvellCf8381Boot::RequestedBytes() const {
    if (phase_ == Phase::Header) return kHeaderBytes;
    if (phase_ == Phase::Data) return remaining_ < kMaxBlockBytes ? remaining_ : kMaxBlockBytes;
    return 0u;
}

uint8_t MarvellCf8381Boot::Scratch() const { return Running() ? 0x5Au : 0u; }
bool MarvellCf8381Boot::CommandReady() const { return phase_ != Phase::Failed; }
bool MarvellCf8381Boot::Running() const { return phase_ == Phase::Running; }

void MarvellCf8381Boot::SaveState(StateWriter& w) const {
    w.Write<uint8_t>("phase", static_cast<uint8_t>(phase_));
    w.Write("record_remaining", remaining_);
    w.Write("received_helper", received_helper_);
    w.Write("received_main", received_main_);
}

void MarvellCf8381Boot::RestoreState(StateReader& r) {
    uint8_t phase = 0;
    r.Read("phase", phase);
    r.Read("record_remaining", remaining_);
    r.Read("received_helper", received_helper_);
    r.Read("received_main", received_main_);
    if (phase > static_cast<uint8_t>(Phase::Failed) ||
        (phase == static_cast<uint8_t>(Phase::Data) && (remaining_ == 0u || (remaining_ & 1u))))
        r.Reject("CF8381 firmware download phase %u, %u bytes remaining", phase, remaining_);
    phase_ = static_cast<Phase>(phase);
}

}
