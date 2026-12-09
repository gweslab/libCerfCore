#pragma once

#include <cstdint>

#include <cerfcore/core/service.h>
#include <cerfengine/engine_setup.h>
#include <cerfengine/mips/mips_cpu_state.h>

namespace cerfcore {

enum class MipsParityRegisters { kAbsent, kVr4100Parity, kVr4100Compatible, kVr5000Parity };

class MipsProcessorConfig : public Service {
public:
    using Service::Service;

    bool ShouldRegister() override;
    void OnReady() override;

    uint32_t     Prid()         const { return prid_; }
    uint32_t     TlbSize()      const { return tlb_size_; }
    uint32_t     MinPageShift() const { return min_page_shift_; }
    uint32_t     PhysAddrMask() const { return phys_addr_mask_; }
    cerfengine::MipsIsaLevel IsaLevel() const { return isa_level_; }
    uint32_t     DeviceIpMask() const { return device_ip_mask_; }

    uint32_t ConfigReset()    const { return config_reset_; }
    uint32_t ConfigWritable() const { return config_writable_; }
    uint32_t StatusReset()    const { return status_reset_; }
    uint32_t StatusWritable() const { return status_writable_; }

    bool HasFpu()              const { return fpu_; }
    bool HasLlsc()             const { return llsc_; }
    bool HasCounter()          const { return counter_; }
    bool HasWatch()            const { return watch_; }
    bool HasVr41xxPowerModes() const { return vr41xx_power_modes_; }
    bool PowerModeSetsIe()     const { return power_mode_sets_ie_; }
    bool HasMips16()           const { return mips16_; }
    bool HasMips16Syscall()    const { return mips16_syscall_; }
    bool HasTx39MultiplyAdd()  const { return tx39_multiply_add_; }
    bool HasMaccDmacc()        const { return macc_dmacc_; }
    bool HasMadd16Dmadd16()    const { return madd16_dmadd16_; }
    bool Cop1Cop2Unusable()    const { return cop1_cop2_unusable_; }

    bool HasCp0Reg(uint32_t rd) const {
        if (rd == cerfengine::MipsCp0::kCount   || rd == cerfengine::MipsCp0::kCompare) return HasCounter();
        if (rd == cerfengine::MipsCp0::kWatchLo || rd == cerfengine::MipsCp0::kWatchHi) return HasWatch();
        if (rd == cerfengine::MipsCp0::kCacheErr) return HasVr4100ParityRegisters();
        return true;
    }

    bool HasVr4100ParityRegisters() const {
        return parity_registers_ == MipsParityRegisters::kVr4100Parity ||
               parity_registers_ == MipsParityRegisters::kVr4100Compatible;
    }

    bool HasVr4100CacheParity() const { return parity_registers_ == MipsParityRegisters::kVr4100Parity; }

private:
    uint32_t     prid_           = 0;
    uint32_t     tlb_size_       = 0;
    uint32_t     min_page_shift_ = 0;
    uint32_t     phys_addr_mask_ = 0;
    uint32_t     device_ip_mask_ = 0;
    uint32_t     config_reset_    = 0;
    uint32_t     config_writable_ = 0;
    uint32_t     status_reset_    = 0;
    uint32_t     status_writable_ = 0;
    cerfengine::MipsIsaLevel isa_level_ = cerfengine::MipsIsaLevel::kMips1;
    MipsParityRegisters      parity_registers_ = MipsParityRegisters::kAbsent;

    bool fpu_                = false;
    bool llsc_               = false;
    bool counter_            = false;
    bool watch_              = false;
    bool vr41xx_power_modes_ = false;
    bool power_mode_sets_ie_ = false;
    bool mips16_             = false;
    bool mips16_syscall_     = false;
    bool tx39_multiply_add_  = false;
    bool macc_dmacc_         = false;
    bool madd16_dmadd16_     = false;
    bool cop1_cop2_unusable_ = false;
};

}
