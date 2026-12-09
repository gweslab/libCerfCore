#include "nec_upd89041_interrupts.h"

#include "../../core/board_parts.h"
#include "../../socs/vr41xx/vr41xx_giu.h"
#include "../peripheral_dispatcher.h"
#include "nec_upd89041_part_id.h"
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/socs/guest_cpu_reset.h>

namespace cerfcore {

REGISTER_SERVICE(NecUpd89041Interrupts);

namespace {

constexpr uint32_t kCompanionBase      = 0x0A000000u;
constexpr int      kCascadeGiuPin      = 0;
constexpr uint32_t kOffUpperWordsFirst = 0x0050u;
constexpr uint32_t kOffUpperWordsEnd   = 0x005Cu;

}

bool NecUpd89041Interrupts::ShouldRegister() { return emu_.Get<BoardParts>().Has(PartId::NecUpd89041); }

void NecUpd89041Interrupts::OnReady() {
    emu_.Get<PeripheralDispatcher>().Register(this);
    emu_.Get<GuestCpuReset>().RegisterResetListener([this](ResetLineKind kind) {
        if (kind == ResetLineKind::Rtc) interrupts_.PowerOn();
    });
    emu_.Get<GuestCpuReset>().RegisterResetReleaseListener([this] { DriveCascade(); });
}

uint32_t NecUpd89041Interrupts::MmioBase() const { return kCompanionBase + CasioCompanionInterrupts::kBlockOffset; }

uint32_t NecUpd89041Interrupts::MmioSize() const { return kOffUpperWordsEnd - CasioCompanionInterrupts::kBlockOffset; }

uint32_t NecUpd89041Interrupts::ReadWord(uint32_t addr) { return Load("companion interrupt ReadWord", addr); }

void NecUpd89041Interrupts::WriteWord(uint32_t addr, uint32_t value) {
    Store("companion interrupt WriteWord", addr, value);
}

uint16_t NecUpd89041Interrupts::ReadHalf(uint32_t addr) {
    if (!OnSourceWord(addr)) HaltUnsupportedAccess("companion interrupt ReadHalf", addr, 0);
    return static_cast<uint16_t>(Load("companion interrupt ReadHalf", addr));
}

void NecUpd89041Interrupts::WriteHalf(uint32_t addr, uint16_t value) {
    if (!OnSourceWord(addr)) HaltUnsupportedAccess("companion interrupt WriteHalf", addr, value);
    Store("companion interrupt WriteHalf", addr, value);
}

bool NecUpd89041Interrupts::OnSourceWord(uint32_t addr) const {
    uint32_t source = 0;
    const uint32_t off = addr - kCompanionBase;
    return CasioCompanionInterrupts::Owns(off) && CasioCompanionInterrupts::SourceWord(off, source);
}

uint32_t NecUpd89041Interrupts::Load(const char* op, uint32_t addr) {
    uint32_t value = 0;
    if (interrupts_.Read(addr - kCompanionBase, raw_sources_.load(std::memory_order_acquire), value) !=
        CasioCompanionInterrupts::Access::kHandled)
        HaltUnsupportedAccess(op, addr, 0);
    return value;
}

void NecUpd89041Interrupts::Store(const char* op, uint32_t addr, uint32_t value) {
    const uint32_t off = addr - kCompanionBase;
    if (off >= kOffUpperWordsFirst) {
        if (value != 0u || (off & 3u) != 0u) HaltUnsupportedAccess(op, addr, value);
        return;
    }
    if (interrupts_.Write(off, value) != CasioCompanionInterrupts::Access::kHandled)
        HaltUnsupportedAccess(op, addr, value);
    uint32_t source = 0;
    if (CasioCompanionInterrupts::SourceWord(off, source) && word_written_[source]) word_written_[source]();
    DriveCascade();
}

void NecUpd89041Interrupts::RegisterSourceWordWriteListener(uint32_t source, std::function<void()> fn) {
    word_written_[source] = std::move(fn);
}

void NecUpd89041Interrupts::DriveCascade() {
    std::lock_guard<std::mutex> lk(cascade_mtx_);
    DriveCascadeLocked();
}

void NecUpd89041Interrupts::DriveCascadeLocked() {
    emu_.Get<Vr41xxGiu>().SetPinLevel(kCascadeGiuPin,
                                      interrupts_.Line(raw_sources_.load(std::memory_order_acquire)));
}

void NecUpd89041Interrupts::SaveState(StateWriter& w) { interrupts_.SaveState(w); }
void NecUpd89041Interrupts::RestoreState(StateReader& r) { interrupts_.RestoreState(r); }

}
