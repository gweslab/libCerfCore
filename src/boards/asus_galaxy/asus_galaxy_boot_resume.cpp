#include "asus_galaxy_family_id.h"
#include "../../cpu/arm/arm_cp15_registers.h"
#include "../../execution/engine_bridge.h"
#include "../../socs/pxa27x/pxa27x_power_manager.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/core/log.h>
#include <cerfcore/cpu/emulated_memory.h>
#include <cerfcore/socs/guest_cpu_reset.h>
#include <cerfengine/arm/arm_cpu.h>

#include <bit>

namespace cerfcore {
namespace {

constexpr uint32_t kSaveBlock = 0xA0001000u;
constexpr uint32_t kCountOffset = 0x04u;
constexpr uint32_t kPcOffset = 0x08u;
constexpr uint32_t kContextOffset = 0x0Cu;
constexpr uint32_t kControlOffset = 0x38u;
constexpr uint32_t kAuxOffset = 0x3Cu;
constexpr uint32_t kTtbOffset = 0x40u;
constexpr uint32_t kDomainOffset = 0x44u;
constexpr uint32_t kPidOffset = 0x48u;
constexpr uint32_t kMaxSavedWords = 0x200u;
constexpr uint32_t kPssrOffset = 0x04u;
constexpr uint32_t kPsprOffset = 0x08u;
constexpr uint32_t kRcsrOffset = 0x30u;
constexpr uint32_t kResetMask = 0x0Fu;
constexpr uint32_t kSleepStatusMask = 0x3Fu;

class AsusGalaxyBootResume final : public Service {
public:
    using Service::Service;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::AsusGalaxy;
    }

    void OnReady() override {
        auto& reset = emu_.Get<GuestCpuReset>();
        reset.RegisterResetListener([this, &reset](ResetLineKind) {
            // A host reboot can replace a wake request before the CPU takes the reset.
            if (reset.DeliveredResetWasResume()) ApplyPendingResume();
        });
    }

private:
    void ApplyPendingResume() {
        auto& pm = emu_.Get<Pxa27xPowerManager>();
        const uint32_t base = pm.MmioBase();
        const uint32_t scratch = pm.ReadWord(base + kPsprOffset);
        if (scratch & 0x80000000u)
            emu_.Get<Fatal>().Die("ASUS Galaxy sleep exit with PSPR 0x%08X", scratch);

        auto& ram = emu_.Get<EmulatedMemory>();
        const uint32_t count = ram.ReadWord(kSaveBlock + kCountOffset);
        if (count < kPidOffset / 4u || count > kMaxSavedWords)
            emu_.Get<Fatal>().Die("ASUS Galaxy sleep save block has %u words", count);
        uint32_t checksum = 0x5A72u;
        for (uint32_t i = 1; i <= count; ++i)
            checksum = std::rotl(checksum + ram.ReadWord(kSaveBlock + i * 4u), 1);
        const uint32_t expected = ram.ReadWord(kSaveBlock);
        if (checksum != expected)
            emu_.Get<Fatal>().Die("ASUS Galaxy sleep save block checksum 0x%08X, expected 0x%08X", checksum, expected);

        const uint32_t reset = pm.ReadWord(base + kRcsrOffset) & kResetMask;
        const uint32_t sleep = pm.ReadWord(base + kPssrOffset) & kSleepStatusMask;
        pm.WriteWord(base + kRcsrOffset, kResetMask);

        auto& cp15 = emu_.Get<ArmCp15Registers>();
        cp15.SetPendingResumeMmu(ram.ReadWord(kSaveBlock + kControlOffset),
                                 ram.ReadWord(kSaveBlock + kTtbOffset),
                                 ram.ReadWord(kSaveBlock + kDomainOffset),
                                 ram.ReadWord(kSaveBlock + kPidOffset));
        cp15.SetPendingResumeAuxControl(ram.ReadWord(kSaveBlock + kAuxOffset));
        auto& cpu = emu_.Get<EngineBridge>().Engine().Get<cerfengine::ArmCpu>();
        cpu.State()->gprs[0] = ram.ReadWord(kSaveBlock + kContextOffset);
        cpu.State()->gprs[1] = reset | (sleep << 16);
        const uint32_t pc = ram.ReadWord(kSaveBlock + kPcOffset);
        cpu.SetPendingResumeVector(pc);
        LOG(SocReset, "ASUS Galaxy sleep exit: resume PC 0x%08X, cause 0x%08X\n", pc, cpu.State()->gprs[1]);
    }
};

}

REGISTER_SERVICE(AsusGalaxyBootResume);

}
