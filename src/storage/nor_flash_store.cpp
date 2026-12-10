#include "nor_flash_store.h"

#include "../boards/page_table_builder.h"
#include "overlay_runs.h"
#include <cerfcore/boards/board_context.h>
#include <cerfcore/cpu/emulated_memory.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/cerf_paths.h>
#include <cerfcore/core/device_config.h>
#include <cerfcore/core/device_config_keys.h>
#include <cerfcore/core/device_file_types.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/core/host_file_bytes.h>
#include <cerfcore/host/machine_object_tree.h>
#include <cerfcore/state/state_stream.h>

#include <utility>
#include <vector>

namespace cerfcore {

REGISTER_SERVICE(NorFlashStore);

namespace {

constexpr cerf::overlay_runs::Fields kOverlayRunFields{"overlay_run_count", "overlay_run_offset",
                                                       "overlay_run_length"};

}

NorFlashStore::NorFlashStore(CerfEmulator& emu)
    : Service(emu), storage_([this](const char* message) { emu_.Get<Fatal>().UserError("%s", message); }) {}

std::string NorFlashStore::ImagePath() const {
    const DeviceConfig& cfg = emu_.Get<DeviceConfig>();
    return ResolveDeviceFile(cfg.device_name, cfg.storage_nor);
}

bool NorFlashStore::ShouldRegister() {
    for (const DeviceFileType& type :
         emu_.Get<DeviceFileTypes>().ForBoard(emu_.Get<BoardContext>().GetBoardId())) {
        if (type.section == DeviceFileSection::kStorage && type.id == config_key::kStorageNor)
            return HostFileNonEmpty(ImagePath());
    }
    return false;
}

void NorFlashStore::OnReady() {
    emu_.Get<MachineObjectTree>().Add(this);
    for (const auto& region : emu_.Get<PageTableBuilder>().BackedMemoryRegions()) {
        if (region.kind != MemoryKind::kStorage) continue;
        Load(emu_.Get<EmulatedMemory>().Translate(region.pa_base), region.size);
        pa_base_ = region.pa_base;
        return;
    }
}

void NorFlashStore::Load(uint8_t* array, uint32_t size) {
    storage_.Bind(kObjectName, ImagePath(), array, size, host_platform::FileMode::kReadWriteExisting);
    array_ = array;
    size_  = size;
}

void NorFlashStore::Overlay(uint32_t offset, const uint8_t* bytes, uint32_t length) {
    for (uint32_t i = 0; i < length; ++i) {
        OverlayByte& entry = overlay_[offset + i];
        entry.injected = bytes[i];
        SetOverlayActive(offset + i, entry, true);
    }
}

void NorFlashStore::DropOverlay(uint32_t offset, uint32_t length) {
    for (auto it = overlay_.lower_bound(offset);
         it != overlay_.end() && it->first < uint64_t(offset) + length; ++it)
        SetOverlayActive(it->first, it->second, false);
}

void NorFlashStore::SetOverlayActive(uint32_t offset, OverlayByte& entry, bool active) {
    if (active) {
        if (!entry.active) entry.pristine = array_[offset];
        array_[offset] = entry.injected;
    } else if (entry.active) {
        array_[offset] = entry.pristine;
    }
    entry.active = active;
}

void NorFlashStore::SaveState(StateWriter& w) const {
    std::vector<uint32_t> active;
    for (const auto& [offset, entry] : overlay_)
        if (entry.active) active.push_back(offset);
    cerf::overlay_runs::Save(w, kOverlayRunFields, active);
}

void NorFlashStore::RestoreState(StateReader& r) {
    const cerf::overlay_runs::Runs runs = cerf::overlay_runs::Load(r, kOverlayRunFields);
    size_t cursor = 0;
    for (auto& [offset, entry] : overlay_)
        SetOverlayActive(offset, entry, cerf::overlay_runs::Covers(runs, cursor, offset));
}

void NorFlashStore::Store(uint32_t offset, const uint8_t* bytes, uint32_t length) {
    storage_.WriteAt(offset, bytes, length);
    MarkTx();
}

}
