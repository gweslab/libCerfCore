#pragma once

#include "sd_memory_card.h"
#include <cerfcore/host/machine_socket.h>

#include <mutex>

namespace cerfcore {

class SdMemoryCardSocket : public SdMemoryCard, public MachineSocket {
public:
    using SdMemoryCard::SdMemoryCard;

    void OnReady() override;
    MachineObjectKind ObjectKind() const override { return MachineObjectKind::kMediaSocket; }
    std::optional<InsertedItem> Inserted() const override;
    std::vector<InsertableType> Accepted() const override;
    void Eject() override;
    void SaveState(StateWriter& w) override;
    void RestoreState(StateReader& r) override;
    void PostRestore() override;

protected:
    void InsertAccepted(const std::string&, const std::string&, const std::string&) override;
    virtual void MediaPresenceChanged(bool present) = 0;

private:
    static std::unique_ptr<DiskImage> OpenImage(const std::string& path, uint64_t& size);
    void Attach(std::unique_ptr<DiskImage> image, std::string path, uint64_t size);

    mutable std::mutex media_mutex_;
    std::string path_;
    uint64_t size_ = 0;
};

}
