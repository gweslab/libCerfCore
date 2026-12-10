#pragma once

#include <cstdint>

namespace cerfcore {

enum class CasioCompanionAccess : uint8_t { kNotMine, kHandled, kRejected };

template <uint32_t kOffset, uint32_t kBytes, class AccessType = CasioCompanionAccess>
class CasioCompanionBlock {
public:
    using Access = AccessType;

    static constexpr uint32_t kBlockOffset = kOffset;
    static constexpr uint32_t kBlockBytes  = kBytes;

    static bool Owns(uint32_t companion_off) {
        return companion_off >= kBlockOffset && companion_off < kBlockOffset + kBlockBytes;
    }
};

}
