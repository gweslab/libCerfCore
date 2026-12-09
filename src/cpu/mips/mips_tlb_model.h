#pragma once

#include <cstdint>

#include <cerfcore/core/service.h>
#include <cerfengine/mips/mips_system_host.h>
#include <cerfengine/mips/mips_tlb_context.h>
#include "../../core/deferred_service.h"
#include "../../execution/guest_cycle_clock.h"

namespace cerfengine { struct MipsCpuState; }

namespace cerfcore {

class StateWriter;
class StateReader;

class MipsTlbModel : public Service {
public:
    using Service::Service;

    virtual cerfengine::MipsTlbHooks Hooks()                        = 0;
    virtual uint32_t RandomIndex(cerfengine::MipsCpuState* st)    = 0;
    virtual uint32_t RandomRegister(cerfengine::MipsCpuState* st) = 0;

    void ResetRandom();
    void TlbReplaced() { ++tlb_generation_; }

    void SaveState(StateWriter& w) const;
    void RestoreState(StateReader& r);

protected:
    uint32_t CountDown(uint32_t lower, uint32_t upper) const;
    uint64_t TlbGeneration() const { return tlb_generation_; }

    static void FlushAll(cerfengine::MipsTlbContext& ctx);

private:
    uint64_t Executed() const;

    DeferredService<GuestCycleClock> clock_{emu_};
    uint64_t                         random_base_    = 0;
    uint64_t                         tlb_generation_ = 0;
};

}
