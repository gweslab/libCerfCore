#include "doc_g4_nand_store.h"

#include "../../core/board_parts.h"
#include "doc_g4_nand_factory.h"
#include "doc_g4_nand_read.h"
#include "msystems_diskonchip_g4_part_id.h"
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/cerf_paths.h>
#include <cerfcore/core/device_config.h>
#include <cerfcore/core/fatal.h>
#include <cerfcore/core/host_file_bytes.h>
#include <cerfcore/platform/host_file.h>

namespace cerfcore {

DocG4NandStore::DocG4NandStore(CerfEmulator& emu)
    : Service(emu), file_([this](const char* message) { emu_.Get<Fatal>().UserError("%s", message); }) {}

bool DocG4NandStore::ShouldRegister() {
    return emu_.Get<BoardParts>().Has(PartId::MsystemsDiskonchipG4);
}

void DocG4NandStore::OnReady() {
    constexpr uint32_t size = kBootBlockBytes + DocG4NandRead::kRawImageBytes;
    const auto& cfg = emu_.Get<DeviceConfig>();
    const auto path = ResolveDeviceFile(cfg.device_name, cfg.storage_nand);
    if (!HostFileNonEmpty(path)) {
        auto* factory = emu_.TryGet<DocG4NandFactory>();
        if (!factory || !factory->BuildImage(image_) || image_.size() != size) {
            emu_.Get<Fatal>().UserError("DiskOnChip G4: no usable factory image to initialize '%s'", path.c_str());
        }
        uint32_t error = 0;
        const std::string_view bytes(reinterpret_cast<const char*>(image_.data()), image_.size());
        if (!HostFileNonEmpty(path) && !host_platform::ReplaceHostFileContents(path, bytes, false, error)) {
            emu_.Get<Fatal>().UserError("DiskOnChip G4: cannot initialize '%s' (error %u)", path.c_str(), error);
        }
    }
    image_.resize(size);
    file_.Bind("DiskOnChip G4", path, image_.data(), size, host_platform::FileMode::kReadWriteExisting);
}

std::span<uint8_t> DocG4NandStore::Nand() {
    return std::span(image_).subspan(kBootBlockBytes);
}

std::span<const uint8_t> DocG4NandStore::BootBlock() const {
    return std::span(image_).first(kBootBlockBytes);
}

void DocG4NandStore::PersistNand(size_t offset, uint32_t length) {
    const size_t position = kBootBlockBytes + offset;
    file_.WriteAt(position, image_.data() + position, length);
}

REGISTER_SERVICE(DocG4NandStore);

}
