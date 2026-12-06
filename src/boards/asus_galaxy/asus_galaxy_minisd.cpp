#include "asus_galaxy_family_id.h"
#include "asus_galaxy_io_expander.h"
#include "../../core/deferred_jobs.h"
#include "../../peripherals/mmc/sd_memory_card.h"
#include "../../socs/pxa27x/pxa27x_gpio.h"

#include <cerfcore/boards/board_context.h>
#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/host/machine_object_tree.h>
#include <cerfcore/host/machine_requests.h>
#include <cerfcore/host/machine_socket.h>
#include <cerfcore/platform/host_file.h>
#include <cerfcore/platform/host_path_name.h>
#include <cerfcore/state/state_stream.h>

#include <mutex>

namespace cerfcore {
namespace {

constexpr char kSlotName[] = "MiniSD";
constexpr char kCardType[] = "sd_card";
constexpr char kCardTypeName[] = "SD card";
constexpr uint32_t kPowerGpio = 88u;

class AsusGalaxyMiniSd final : public SdMemoryCard, public MachineSocket {
public:
    using SdMemoryCard::SdMemoryCard;

    bool ShouldRegister() override {
        return emu_.Get<BoardContext>().GetBoardFamilyId() == BoardFamilyId::AsusGalaxy;
    }

    void OnReady() override {
        SdMemoryCard::OnReady();
        emu_.Get<Pxa27xGpio>().RegisterOutputObserver([this](const Pxa2xxGpio::OutputPins& pins, bool) {
            SetPowered(pins.Driven(kPowerGpio) && !pins.High(kPowerGpio));
        });
        emu_.Get<MachineObjectTree>().Add(this);
    }

    std::string ObjectId() const override { return "minisd"; }
    std::string ObjectName() const override { return kSlotName; }
    MachineObjectKind ObjectKind() const override { return MachineObjectKind::kMediaSocket; }

    std::optional<InsertedItem> Inserted() const override {
        std::lock_guard<std::mutex> lock(media_mutex_);
        if (path_.empty()) return std::nullopt;
        return InsertedItem{kCardType, host_platform::HostPathDisplayName(path_), StorageCardFacts{path_, size_}};
    }

    std::vector<InsertableType> Accepted() const override {
        if (Inserted()) return {};
        return {{kCardType, kCardTypeName, {{"choose_image", {}}}}};
    }

    void Eject() override {
        emu_.Get<DeferredJobs>().PostToGuestThread([this] {
            if (!Present()) return;
            Attach({}, {}, 0u);
            ReportEjected();
        });
    }

    void SaveState(StateWriter& w) override {
        std::lock_guard<std::mutex> lock(media_mutex_);
        w.Write<uint32_t>("image_name_length", static_cast<uint32_t>(path_.size()));
        w.WriteBytes("image_name", path_.data(), path_.size());
        w.Write("image_size", size_);
        SdMemoryCard::SaveState(w);
    }

    void RestoreState(StateReader& r) override {
        uint32_t length = 0;
        uint64_t size = 0;
        r.Read("image_name_length", length);
        if (length > 65535u) r.Reject("MiniSD image path length %u", length);
        std::string path(length, '\0');
        r.ReadBytes("image_name", path.data(), path.size());
        r.Read("image_size", size);
        if (path.empty()) {
            Attach({}, {}, 0u);
        } else {
            const auto current = Inserted();
            if (!current || std::get<StorageCardFacts>(current->facts) != StorageCardFacts{path, size}) {
                uint64_t actual = 0;
                auto image = OpenImage(path, actual);
                if (!image || actual != size) r.Reject("MiniSD image %s has changed or cannot be opened", path.c_str());
                Attach(std::move(image), std::move(path), actual);
            }
        }
        SdMemoryCard::RestoreState(r);
    }

    void PostRestore() override {
        Expander().SetCardPresent(Present());
        Changed();
    }

protected:
    uint32_t SlotIndex() const override { return 0u; }

    void InsertAccepted(const std::string&, const std::string&, const std::string&) override {
        MachineRequest request;
        request.kind = MachineRequestKind::kPath;
        request.id = "media_image";
        request.object = this;
        request.extensions = {"img", "bin", "ima"};
        emu_.Get<MachineRequests>().Ask(std::move(request), [this](const MachineReply& reply) {
            if (reply.cancelled) return;
            uint64_t size = 0;
            auto image = OpenImage(reply.path, size);
            if (!image) {
                Failed("image_open_failed", 0, reply.path);
                return;
            }
            auto pending = std::make_shared<std::unique_ptr<DiskImage>>(std::move(image));
            emu_.Get<DeferredJobs>().PostToGuestThread([this, pending, path = reply.path, size] {
                if (Present()) return;
                Attach(std::move(*pending), path, size);
                ReportInserted();
            });
        });
    }

private:
    static std::unique_ptr<DiskImage> OpenImage(const std::string& path, uint64_t& size) {
        if (!host_platform::HostRegularFileSize(path, size) || size % DiskImage::kSectorSize != 0u ||
            !SupportsCapacity(size / DiskImage::kSectorSize))
            return {};
        auto image = std::make_unique<DiskImage>();
        if (!image->Open(path, 0u, false) || image->SectorCount() != size / DiskImage::kSectorSize)
            return {};
        return image;
    }

    AsusGalaxyIoExpander& Expander() const {
        return static_cast<AsusGalaxyIoExpander&>(emu_.Get<Pxa27xI2cDevice>());
    }

    void Attach(std::unique_ptr<DiskImage> image, std::string path, uint64_t size) {
        SetImage(std::move(image));
        {
            std::lock_guard<std::mutex> lock(media_mutex_);
            path_ = std::move(path);
            size_ = size;
        }
        Expander().SetCardPresent(Present());
    }

    mutable std::mutex media_mutex_;
    std::string path_;
    uint64_t size_ = 0;
};

}

REGISTER_SERVICE(AsusGalaxyMiniSd);

}
