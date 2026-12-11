#include "sd_memory_card.h"
#include "emmc_register_encoding.h"

#include <cerfcore/state/state_stream.h>

#include <algorithm>
#include <utility>

namespace cerfcore {
namespace {

constexpr uint32_t kBlockBytes = DiskImage::kSectorSize;
constexpr uint32_t kOcrVoltage = 0x00FF8000u;
constexpr uint32_t kOcrReady = 1u << 31u;
constexpr uint32_t kRca = 1u << 16u;
constexpr uint32_t kReadyForData = 1u << 8u;
constexpr uint32_t kAppCmd = 1u << 5u;
constexpr uint32_t kOutOfRange = 1u << 31u;
constexpr uint32_t kAddressError = 1u << 30u;
constexpr uint32_t kBlockLengthError = 1u << 29u;
constexpr uint32_t kIllegalCommand = 1u << 22u;
constexpr uint32_t kCardError = 1u << 19u;
constexpr SdCardCid kCid = {0x01, 'C', 'F', 'C', 'E', 'R', 'F', '1', 0x10,
                           0x00, 0x00, 0x00, 0x01, 0x00, 0x61, 0x00};
constexpr auto kNone = MmcCommandResult::NoResponse;
constexpr auto kShort = MmcCommandResult::Short;
constexpr auto kLong = MmcCommandResult::Long;

struct Capacity {
    uint32_t size = 0;
    uint32_t multiplier = 0;
    uint32_t block_log2 = 0;
};

Capacity DescribeCapacity(uint64_t sectors) {
    for (uint32_t block_log2 : {9u, 10u}) {
        for (uint32_t mult = 0; mult <= 7u; ++mult) {
            const uint32_t group = 1u << (mult + 2u + block_log2 - 9u);
            const uint64_t count = sectors / group;
            if (count != 0 && count <= 4096u && sectors % group == 0)
                return {static_cast<uint32_t>(count - 1u), mult, block_log2};
        }
    }
    return {};
}

}

bool SdMemoryCard::SupportsCapacity(uint64_t sectors) { return DescribeCapacity(sectors).block_log2 != 0u; }

void SdMemoryCard::SetImage(std::unique_ptr<DiskImage> image) {
    image_ = std::move(image);
    Reset();
}

void SdMemoryCard::SetPowered(bool powered) {
    if (powered_ == powered) return;
    powered_ = powered;
    Reset();
}

void SdMemoryCard::Reset() {
    state_ = State::Idle;
    errors_ = next_sector_ = 0;
    app_ = multiple_ = wide_bus_ = false;
    read_data_.clear();
}

uint32_t SdMemoryCard::Status() const {
    return (uint32_t(state_) << 9u) | kReadyForData | errors_;
}

MmcCommandResult SdMemoryCard::ShortStatus(uint32_t& response) {
    response = Status();
    errors_ = 0;
    return kShort;
}

void SdMemoryCard::Csd(uint32_t response[4]) const {
    const auto capacity = DescribeCapacity(image_->SectorCount());
    std::fill_n(response, 4, 0u);
    PutMmcRegisterBits(response, 112, 8, 0x26);
    PutMmcRegisterBits(response, 96, 8, 0x32);
    PutMmcRegisterBits(response, 84, 12, 0x15);
    PutMmcRegisterBits(response, 80, 4, capacity.block_log2);
    PutMmcRegisterBits(response, 79, 1, capacity.block_log2 > 9u);
    PutMmcRegisterBits(response, 62, 12, capacity.size);
    PutMmcRegisterBits(response, 47, 3, capacity.multiplier);
    PutMmcRegisterBits(response, 46, 1, 1u);
    PutMmcRegisterBits(response, 26, 3, 2u);
    PutMmcRegisterBits(response, 22, 4, capacity.block_log2);
    PutMmcRegisterBits(response, 21, 1, capacity.block_log2 > 9u);
    SealMmcRegister(response);
}

MmcCommandResult SdMemoryCard::Command(uint8_t index, uint32_t argument, uint32_t response[4]) {
    if (!powered_ || !image_) return kNone;
    if (index == 0u) {
        Reset();
        return kNone;
    }
    if (std::exchange(app_, false)) return AppCommand(index, argument, response);
    const uint32_t addressed = argument & 0xFFFF0000u;
    switch (index) {
    case 2u:
        if (state_ != State::Ready) return kNone;
        state_ = State::Ident;
        EncodeEmmcCid(kCid, response);
        return kLong;
    case 3u:
        if (state_ != State::Ident && state_ != State::Standby) return kNone;
        state_ = State::Standby;
        response[0] = kRca | (Status() & 0x1FFFu);
        return kShort;
    case 7u:
        if (addressed == 0u && state_ == State::Transfer) state_ = State::Standby;
        if (addressed != kRca || (state_ != State::Standby && state_ != State::Transfer)) return kNone;
        state_ = State::Transfer;
        return ShortStatus(response[0]);
    case 8u:
    case 52u:
        return kNone;
    case 9u:
    case 10u:
        if (addressed != kRca || state_ != State::Standby) return kNone;
        if (index == 9u) Csd(response);
        else EncodeEmmcCid(kCid, response);
        return kLong;
    case 12u:
        if (state_ != State::Send && state_ != State::Receive && state_ != State::Transfer) return kNone;
        state_ = State::Transfer;
        read_data_.clear();
        multiple_ = false;
        return ShortStatus(response[0]);
    case 13u:
        if (addressed != kRca || state_ < State::Standby) return kNone;
        return ShortStatus(response[0]);
    case 16u:
        if (state_ != State::Transfer) return kNone;
        if (argument != kBlockBytes) errors_ |= kBlockLengthError;
        return ShortStatus(response[0]);
    case 17u:
    case 18u:
    case 24u:
    case 25u:
        return StartTransfer(index, argument, response[0]);
    case 55u:
        if (addressed != (state_ >= State::Standby ? kRca : 0u)) return kNone;
        app_ = true;
        response[0] = Status() | kAppCmd;
        errors_ = 0;
        return kShort;
    }
    if (state_ < State::Standby) return kNone;
    errors_ |= kIllegalCommand;
    return ShortStatus(response[0]);
}

MmcCommandResult SdMemoryCard::AppCommand(uint8_t index, uint32_t argument, uint32_t response[4]) {
    if (index == 41u && (state_ == State::Idle || state_ == State::Ready)) {
        if (argument & kOcrVoltage) state_ = State::Ready;
        response[0] = kOcrVoltage | (state_ == State::Ready ? kOcrReady : 0u);
        return kShort;
    }
    if (state_ != State::Transfer) return kNone;
    switch (index) {
    case 6u:
        if (argument == 0u || argument == 2u) wide_bus_ = argument == 2u;
        else errors_ |= kIllegalCommand;
        break;
    case 13u:
        read_data_.assign(64u, 0u);
        if (wide_bus_) read_data_[0] = 0x80u;
        state_ = State::Send;
        break;
    case 23u:
        break;
    case 51u:
        read_data_ = {0u, 5u, 0u, 0u, 0u, 0u, 0u, 0u};
        state_ = State::Send;
        break;
    default:
        errors_ |= kIllegalCommand;
        break;
    }
    response[0] = Status() | kAppCmd;
    errors_ = 0;
    return kShort;
}

MmcCommandResult SdMemoryCard::StartTransfer(uint8_t index, uint32_t address, uint32_t& response) {
    if (state_ != State::Transfer) return kNone;
    const uint32_t sector = address / kBlockBytes;
    if (address % kBlockBytes != 0u) errors_ |= kAddressError;
    if (sector >= image_->SectorCount()) errors_ |= kOutOfRange;
    if (errors_ == 0) {
        next_sector_ = sector;
        multiple_ = index == 18u || index == 25u;
        if (index == 17u || index == 18u) {
            LoadSector();
            if (errors_ == 0) state_ = State::Send;
        } else {
            state_ = State::Receive;
        }
    }
    return ShortStatus(response);
}

void SdMemoryCard::LoadSector() {
    read_data_.resize(kBlockBytes);
    if (image_->ReadSectors(next_sector_, 1u, read_data_.data())) ++next_sector_;
    else {
        read_data_.clear();
        errors_ |= kCardError;
    }
}

void SdMemoryCard::NextBlock() {
    if (state_ == State::Send && multiple_) LoadSector();
    else read_data_.clear();
}

void SdMemoryCard::EndDataPhase() {
    read_data_.clear();
    if (state_ == State::Send && !multiple_) state_ = State::Transfer;
}

void SdMemoryCard::ReceiveBlock(const uint8_t* data, uint32_t bytes) {
    if (!image_ || state_ != State::Receive || bytes != kBlockBytes) {
        errors_ |= kCardError;
        return;
    }
    if (image_->WriteSectors(next_sector_, 1u, data)) ++next_sector_;
    else errors_ |= kCardError;
    if (!multiple_) state_ = State::Transfer;
}

void SdMemoryCard::SaveState(StateWriter& w) {
    w.Write("card_state", state_);
    w.Write("card_errors", errors_);
    w.Write("card_next_sector", next_sector_);
    w.Write("card_powered", powered_);
    w.Write("card_app", app_);
    w.Write("card_multiple", multiple_);
    w.Write("card_wide_bus", wide_bus_);
    w.Write<uint32_t>("card_read_size", static_cast<uint32_t>(read_data_.size()));
    w.WriteBytes("card_read_data", read_data_.data(), read_data_.size());
}

void SdMemoryCard::RestoreState(StateReader& r) {
    uint32_t read_size = 0;
    r.Read("card_state", state_);
    r.Read("card_errors", errors_);
    r.Read("card_next_sector", next_sector_);
    r.Read("card_powered", powered_);
    r.Read("card_app", app_);
    r.Read("card_multiple", multiple_);
    r.Read("card_wide_bus", wide_bus_);
    r.Read("card_read_size", read_size);
    if (read_size > kBlockBytes || state_ > State::Receive ||
        ((!image_ || !powered_) && (state_ != State::Idle || read_size != 0u)) ||
        (image_ && next_sector_ > image_->SectorCount()))
        r.Reject("SD memory state %u, sector %u, read size %u", unsigned(state_), next_sector_, read_size);
    read_data_.resize(read_size);
    r.ReadBytes("card_read_data", read_data_.data(), read_data_.size());
}

}
