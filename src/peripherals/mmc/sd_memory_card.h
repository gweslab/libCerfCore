#pragma once

#include "mmc_card.h"
#include "../../storage/disk_image.h"

#include <memory>

namespace cerfcore {

class SdMemoryCard : public MmcCard {
public:
    using MmcCard::MmcCard;

    static bool SupportsCapacity(uint64_t sectors);
    void SetImage(std::unique_ptr<DiskImage> image);
    void SetPowered(bool powered);
    bool Present() const { return image_ != nullptr; }

    MmcCommandResult Command(uint8_t index, uint32_t argument, uint32_t response[4]) override;
    const std::vector<uint8_t>& ReadData() const override { return read_data_; }
    void NextBlock() override;
    void EndDataPhase() override;
    void ReceiveBlock(const uint8_t* data, uint32_t bytes) override;
    void Reset() override;
    void SaveState(StateWriter& w) override;
    void RestoreState(StateReader& r) override;

private:
    enum class State : uint8_t { Idle, Ready, Ident, Standby, Transfer, Send, Receive };

    uint32_t Status() const;
    MmcCommandResult AppCommand(uint8_t index, uint32_t argument, uint32_t response[4]);
    MmcCommandResult StartTransfer(uint8_t index, uint32_t address, uint32_t& response);
    MmcCommandResult ShortStatus(uint32_t& response);
    void LoadSector();
    void Csd(uint32_t response[4]) const;

    std::unique_ptr<DiskImage> image_;
    std::vector<uint8_t> read_data_;
    State state_ = State::Idle;
    uint32_t errors_ = 0;
    uint32_t next_sector_ = 0;
    bool powered_ = false;
    bool app_ = false;
    bool multiple_ = false;
    bool wide_bus_ = false;
};

}
