#include "../mips/mips_cp0_model.h"

#include <cstddef>
#include <cstdint>

#include <cerfcore/boards/board_context.h>
#include "../../socs/vr4101/vr4101_id.h"
#include "../../socs/vr4102/vr4102_id.h"
#include "../../socs/vr4111/vr4111_id.h"
#include "../../socs/vr4121/vr4121_id.h"
#include "../../socs/vr4122/vr4122_id.h"
#include "../../socs/vr4131/vr4131_id.h"
#include "../vr5500/vr5500_id.h"
#include <cerfcore/core/cerf_emulator.h>
#include <cerfengine/mips/mips_cpu.h>
#include <cerfengine/mips/mips_cpu_state.h>
#include "../../execution/mips_engine_bridge.h"
#include "../mips/mips_core_clock.h"
#include "../mips/mips_cp0_field_limits.h"
#include "../mips/mips_cp0_ops.h"
#include "../mips_processor_config.h"

namespace cerfcore {

namespace {

constexpr uint32_t kConfigEcShift = 28u;
constexpr uint32_t kConfigM16     = 1u << 20;
constexpr uint32_t kVr4100PErrBits = 0x000000FFu;
constexpr uint32_t kVr4100CacheErrBits = 0xB60007FFu;

int32_t RegOffset(uint32_t rd) {
    switch (rd) {
        case cerfengine::MipsCp0::kIndex:    return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_index));
        case cerfengine::MipsCp0::kRandom:   return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_random));
        case cerfengine::MipsCp0::kEntryLo0: return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_entrylo0));
        case cerfengine::MipsCp0::kEntryLo1: return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_entrylo1));
        case cerfengine::MipsCp0::kContext:  return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_context));
        case cerfengine::MipsCp0::kPageMask: return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_pagemask));
        case cerfengine::MipsCp0::kWired:    return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_wired));
        case cerfengine::MipsCp0::kBadVAddr: return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_badvaddr));
        case cerfengine::MipsCp0::kCount:    return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, count_save));
        case cerfengine::MipsCp0::kEntryHi:  return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_entryhi));
        case cerfengine::MipsCp0::kCompare:  return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_compare));
        case cerfengine::MipsCp0::kStatus:   return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_status));
        case cerfengine::MipsCp0::kCause:    return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_cause));
        case cerfengine::MipsCp0::kEPC:      return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_epc));
        case cerfengine::MipsCp0::kPRId:     return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_prid));
        case cerfengine::MipsCp0::kConfig:   return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_config));
        case cerfengine::MipsCp0::kWatchLo:  return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_watchlo));
        case cerfengine::MipsCp0::kWatchHi:  return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_watchhi));
        case cerfengine::MipsCp0::kTagLo:    return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_taglo));
        case cerfengine::MipsCp0::kTagHi:    return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_taghi));
        case cerfengine::MipsCp0::kErrorEPC: return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_errorepc));
        case cerfengine::MipsCp0::kLLAddr:   return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_lladdr));
        case cerfengine::MipsCp0::kXContext: return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_xcontext));
        case cerfengine::MipsCp0::kECC:      return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_ecc));
        case cerfengine::MipsCp0::kCacheErr: return static_cast<int32_t>(offsetof(cerfengine::MipsCpuState, cp0_cacheerr));
        default:                 return -1;
    }
}

class MipsCp0ModelR4000 : public MipsCp0Model {
public:
    using MipsCp0Model::MipsCp0Model;

    bool ShouldRegister() override {
        const std::string_view soc = emu_.Get<BoardContext>().GetSocId();
        return soc == SocId::Vr4101 || soc == SocId::Vr4102 || soc == SocId::Vr4111 ||
               soc == SocId::Vr4121 || soc == SocId::Vr4122 || soc == SocId::Vr4131 ||
               soc == SocId::Vr5500;
    }

    void OnReady() override {
        config_ = &emu_.Get<MipsProcessorConfig>();
        limits_ = &emu_.Get<MipsCp0FieldLimits>();
        ops_    = &emu_.Get<MipsCp0Ops>();
        MipsEngineBridge& bridge = emu_.Get<MipsEngineBridge>();
        cpu_state_ = bridge.Engine().Get<cerfengine::MipsCpu>().State();
        core_clock_ = &emu_.Get<MipsCoreClock>();
        bridge.RegisterResetListener([this] { ApplyColdReset(); });
        ApplyColdReset();
    }

    cerfengine::MipsCp0Decision Decide(uint32_t rd) override {
        cerfengine::MipsCp0Decision d;
        const int32_t off = RegOffset(rd);
        if (off < 0 || !config_->HasCp0Reg(rd)) {
            return d;
        }
        d.present  = true;
        d.offset   = off;
        d.writable = RegWritable(rd);
        if (rd == cerfengine::MipsCp0::kRandom) {
            d.read         = &MipsCp0Ops::ReadRandom;
            d.read_context = ops_;
        }
        if (rd == cerfengine::MipsCp0::kCount) {
            d.read          = &MipsCp0Ops::ReadCount;
            d.read_context  = ops_;
            d.write         = &MipsCp0Ops::WriteCount;
            d.write_context = ops_;
        }
        if (rd == cerfengine::MipsCp0::kCompare) {
            d.write         = &MipsCp0Ops::WriteCompare;
            d.write_context = ops_;
        }
        if (rd == cerfengine::MipsCp0::kWired) {
            d.write         = &MipsCp0Ops::WriteWired;
            d.write_context = ops_;
        }
        if (rd == cerfengine::MipsCp0::kEntryHi) {
            d.write         = &MipsCp0Ops::WriteEntryHiR4000;
            d.write_context = ops_;
        }
        if (rd == cerfengine::MipsCp0::kStatus) {
            d.write_mask  = config_->StatusWritable();
            d.fixed_mask  = limits_->Status().mask;
            d.fixed_value = limits_->Status().value;
        }
        if (rd == cerfengine::MipsCp0::kConfig) {
            d.write_mask  = config_->ConfigWritable();
            d.fixed_mask  = limits_->Config().mask;
            d.fixed_value = limits_->Config().value;
        }
        if (rd == cerfengine::MipsCp0::kCause) {
            d.write_mask = kMipsCauseSoftwareIp;
        }
        if (rd == cerfengine::MipsCp0::kECC && config_->HasVr4100ParityRegisters()) {
            d.write_mask = kVr4100PErrBits;
        }
        if (rd == cerfengine::MipsCp0::kCacheErr) {
            if (config_->HasVr4100CacheParity()) {
                d.write_mask = kVr4100CacheErrBits;
            } else {
                d.writable = false;
            }
        }
        return d;
    }

private:
    void ApplyColdReset() {
        uint32_t config = config_->ConfigReset() | (core_clock_->ConfigEc() << kConfigEcShift);
        if (config_->HasMips16()) config |= kConfigM16;
        cpu_state_->cp0_status = config_->StatusReset();
        cpu_state_->cp0_config = config;
        cpu_state_->cp0_wired  = 0;
    }

    MipsProcessorConfig*      config_     = nullptr;
    MipsCp0FieldLimits*       limits_     = nullptr;
    MipsCp0Ops*               ops_        = nullptr;
    MipsCoreClock*            core_clock_ = nullptr;
    cerfengine::MipsCpuState* cpu_state_  = nullptr;
};

}

REGISTER_SERVICE_AS(MipsCp0ModelR4000, MipsCp0Model);

}
