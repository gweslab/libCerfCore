#pragma once

#include <atomic>
#include <cstdint>
#include <string_view>

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/log.h>
#include "../../cpu/mips/mips_reserved_space.h"
#include "vr41xx_illegal_access_recorder.h"

namespace cerfcore {

struct Vr41xxReservedRange {
    uint32_t first = 0;
    uint32_t last  = 0;
};

template <const std::string_view& Soc, const auto& kRanges>
class Vr41xxReservedSpace final : public MipsReservedSpace {
public:
    using MipsReservedSpace::MipsReservedSpace;

    bool ShouldRegister() override { return emu_.Get<BoardContext>().GetSocId() == Soc; }

    cerfengine::MipsBusAnswer Answer(uint32_t pa, cerfengine::MipsAccess acc) override {
        if (!Reserved(pa)) return cerfengine::MipsBusAnswer::kNone;
        const bool write = acc == cerfengine::MipsAccess::kWrite;
        if (logged_.fetch_add(1u, std::memory_order_relaxed) < kLoggedAccesses) {
            LOG(Periph, "[VR41XX] %s of reserved space pa=0x%08X\n", write ? "write" : "read", pa);
        }
        emu_.Get<Vr41xxIllegalAccessRecorder>().Record(pa, acc);
        return write ? cerfengine::MipsBusAnswer::kDiscarded : cerfengine::MipsBusAnswer::kBusError;
    }

private:
    static constexpr uint32_t kLoggedAccesses = 8u;

    static bool Reserved(uint32_t pa) {
        for (const Vr41xxReservedRange& r : kRanges) {
            if (pa >= r.first && pa <= r.last) return true;
        }
        return false;
    }

    std::atomic<uint32_t> logged_{0u};
};

}
