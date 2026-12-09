#include "mips_tlb_model.h"

#include <cerfengine/mips/mips_cpu_state.h>
#include <cerfcore/state/state_stream.h>

namespace cerfcore {

uint64_t MipsTlbModel::Executed() const { return clock_.Get().ExecutedCycles(); }

uint32_t MipsTlbModel::CountDown(uint32_t lower, uint32_t upper) const {
    const uint64_t span = static_cast<uint64_t>(upper - lower) + 1u;
    return upper - static_cast<uint32_t>((Executed() - random_base_) % span);
}

void MipsTlbModel::ResetRandom() { random_base_ = Executed(); }

void MipsTlbModel::FlushAll(cerfengine::MipsTlbContext& ctx) {
    ctx.InvalidateAddressSpace();
    cerfengine::MipsCpuState* st = ctx.State();
    st->tlb_in_use = st->nb_tlb;
}

void MipsTlbModel::SaveState(StateWriter& w) const {
    const uint64_t elapsed = Executed() - random_base_;
    w.Write("random_elapsed", elapsed);
}

void MipsTlbModel::RestoreState(StateReader& r) {
    uint64_t elapsed = 0;
    r.Read("random_elapsed", elapsed);
    random_base_ = Executed() - elapsed;
}

}
