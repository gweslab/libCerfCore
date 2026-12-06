#include "doc_g4_nand_read.h"

#include <cerfcore/core/byte_order.h>
#include <cerfcore/state/state_stream.h>

#include <algorithm>

namespace cerfcore {

namespace {

constexpr size_t kChipInfoPayloadBytes = DocG4NandRead::kChipInfoBytes + DocG4BchParity{}.size();
constexpr size_t kChipInfoTransferBytes = (kChipInfoPayloadBytes + 3) & ~size_t{3};
constexpr size_t kSectorTailBytes = 2;
constexpr size_t kSectorCheckedBytes = 512 + 8;
constexpr size_t kHammingBytes = 8;
constexpr uint8_t kHammingPolynomial = 0xA1;
constexpr uint16_t kFirstReadStatus = 0x71;
constexpr uint16_t kReadStatus = 0x51;

}

uint8_t ComputeDocG4HammingParity(std::span<const uint8_t, 7> data) {
    uint8_t parity = 0;
    for (uint8_t byte : data) {
        parity ^= byte;
        for (int bit = 0; bit < 8; ++bit) {
            const uint8_t feedback = (parity & 1) != 0 ? kHammingPolynomial : 0;
            parity = static_cast<uint8_t>((parity >> 1) ^ feedback);
        }
    }
    return parity ^ 1;
}

bool DocG4NandRead::SetRawImage(std::span<const uint8_t> image) {
    if (image.size() != kRawImageBytes) return false;
    raw_image_ = image;
    erased_blocks_.fill(0);
    programmed_sectors_.clear();
    ResetTransfer();
    return true;
}

bool DocG4NandRead::EraseBlockForRow(uint16_t row) {
    if (!HasRawImage()) return false;
    const size_t block = row / kRowsPerEraseBlock;
    const uint32_t first = static_cast<uint32_t>(block * kRowsPerEraseBlock * kSectorsPerRow);
    const uint32_t next = first + static_cast<uint32_t>(kRowsPerEraseBlock * kSectorsPerRow);
    programmed_sectors_.erase(programmed_sectors_.lower_bound(first), programmed_sectors_.lower_bound(next));
    erased_blocks_[block] = 1;
    return true;
}

bool DocG4NandRead::ProgramSector(uint16_t row, size_t subpage, std::span<const uint8_t, kSectorBytes> data) {
    if (!HasRawImage() || subpage >= kSectorsPerRow) return false;
    const uint32_t sector = static_cast<uint32_t>(size_t{row} * kSectorsPerRow + subpage);
    auto [it, inserted] = programmed_sectors_.try_emplace(sector);
    if (inserted) {
        if (erased_blocks_[row / kRowsPerEraseBlock]) {
            it->second.fill(0xFF);
        } else {
            const auto original = raw_image_.subspan(size_t{sector} * kSectorBytes, kSectorBytes);
            std::copy(original.begin(), original.end(), it->second.begin());
        }
    }
    for (size_t i = 0; i < kSectorBytes; ++i) it->second[i] &= data[i];
    return true;
}

bool DocG4NandRead::SelectPage(uint32_t address) {
    const uint32_t column = uint32_t{static_cast<uint16_t>(address)} * 2;
    if (column >= page_.size()) return false;

    ResetTransfer();
    row_ = static_cast<uint16_t>(address >> 16);
    column_ = static_cast<uint16_t>(column);
    LoadPage();
    page_selected_ = 1;
    return true;
}

bool DocG4NandRead::BeginChipInfoRead() {
    if (!page_selected_ || transfer_ != Transfer::None) return false;
    if (column_ + kChipInfoTransferBytes > page_.size()) return false;
    BeginRead(Transfer::ChipInfo);
    return true;
}

bool DocG4NandRead::BeginSectorRead(bool bch) {
    if (!page_selected_ || raw_image_.empty()
        || transfer_ != Transfer::None || column_ % kSectorBytes != 0) return false;
    BeginRead(bch ? Transfer::BchSector : Transfer::RawSector);
    return true;
}

bool DocG4NandRead::AdvanceSectorRead(bool bch) {
    if (!ReadingSector() || !Complete() || size_t{column_} + 2 * kSectorBytes > page_.size()) {
        return false;
    }
    column_ += static_cast<uint16_t>(kSectorBytes);
    bytes_read_ = 0;
    BeginRead(bch ? Transfer::BchSector : Transfer::RawSector);
    return true;
}

bool DocG4NandRead::BeginRawRead() {
    if (!page_selected_ || raw_image_.empty()
        || transfer_ != Transfer::None || size_t{column_} + kSpareBytes > page_.size()) return false;
    BeginRead(Transfer::Raw);
    return true;
}

bool DocG4NandRead::BeginHammingRead() {
    if (!page_selected_ || raw_image_.empty() || transfer_ != Transfer::None
        || column_ % kSectorBytes != kSectorBytes - kSpareBytes) return false;
    BeginRead(Transfer::Hamming);
    return true;
}

void DocG4NandRead::BeginRead(Transfer transfer) {
    transfer_ = transfer;
    status_pending_ = 1;
    CalculateSyndrome();
}

size_t DocG4NandRead::TransferBytes() const {
    switch (transfer_) {
        case Transfer::ChipInfo: return kChipInfoTransferBytes;
        case Transfer::BchSector:
        case Transfer::RawSector: return kSectorBytes;
        case Transfer::Raw: return kSpareBytes;
        case Transfer::Hamming: return kHammingBytes;
        default: return 0;
    }
}

bool DocG4NandRead::ReadingSector() const {
    return transfer_ == Transfer::BchSector || transfer_ == Transfer::RawSector;
}

bool DocG4NandRead::HasLatchedTail() const {
    return ReadingSector() || transfer_ == Transfer::Hamming;
}

bool DocG4NandRead::AllowsWordReads() const {
    return ReadingSector() || transfer_ == Transfer::Raw;
}

std::optional<uint32_t> DocG4NandRead::ReadData(size_t width) {
    if (width != 1 && width != 2 && width != 4) return std::nullopt;
    if (status_pending_ != 0) {
        if (width != 2) return std::nullopt;
        status_pending_ = 0;
        const uint16_t status = first_status_ != 0 ? kFirstReadStatus : kReadStatus;
        first_status_ = 0;
        return status;
    }
    const size_t data_bytes = TransferBytes() - (HasLatchedTail() ? kSectorTailBytes : 0);
    if (size_t{bytes_read_} + width > data_bytes || size_t{column_} + bytes_read_ + width > page_.size()) {
        return std::nullopt;
    }
    const auto value = cerf::le::UN(page_.data() + column_ + bytes_read_, width);
    bytes_read_ += static_cast<uint16_t>(width);
    return static_cast<uint32_t>(value);
}

std::optional<uint16_t> DocG4NandRead::ReadLatchedTail() {
    if (!HasLatchedTail() || bytes_read_ != TransferBytes() - kSectorTailBytes
        || size_t{column_} + TransferBytes() > page_.size()) {
        return std::nullopt;
    }
    const auto tail = cerf::le::U16(page_.data() + column_ + bytes_read_);
    bytes_read_ += kSectorTailBytes;
    return tail;
}

std::optional<uint8_t> DocG4NandRead::ReadHammingSyndrome() const {
    if (transfer_ != Transfer::Hamming || !Complete()
        || size_t{column_} + kHammingBytes > page_.size()) return std::nullopt;

    const auto data = std::span<const uint8_t, kHammingBytes - 1>{page_.data() + column_, kHammingBytes - 1};
    return static_cast<uint8_t>(ComputeDocG4HammingParity(data) ^ page_[column_ + kHammingBytes - 1]);
}

bool DocG4NandRead::HammingPageWritten() const {
    return transfer_ == Transfer::Hamming && Complete() && size_t{column_} + kSpareBytes <= page_.size()
        && page_[column_ + kSpareBytes - 1] == 0;
}

bool DocG4NandRead::Complete() const {
    return transfer_ != Transfer::None && status_pending_ == 0 && bytes_read_ == TransferBytes();
}

bool DocG4NandRead::BchError() const {
    return std::any_of(syndrome_.begin(), syndrome_.end(), [](uint8_t byte) { return byte != 0; });
}

std::optional<uint16_t> DocG4NandRead::ReadSyndrome(size_t index, size_t width) const {
    if (index >= syndrome_.size() || (width != 1 && width != 2)) return std::nullopt;
    // On the 16-bit host, the seventh syndrome byte occupies the last word's low lane.
    const size_t available = std::min(width, syndrome_.size() - index);
    return static_cast<uint16_t>(cerf::le::UN(syndrome_.data() + index, available));
}

void DocG4NandRead::ResetTransfer() {
    transfer_ = Transfer::None;
    row_ = 0;
    column_ = 0;
    bytes_read_ = 0;
    page_selected_ = 0;
    status_pending_ = 0;
    syndrome_.fill(0);
}

void DocG4NandRead::ResetController() {
    ResetTransfer();
    first_status_ = 1;
}

void DocG4NandRead::SaveState(StateWriter& writer) const {
    writer.WriteBytes("nand_erased_blocks", erased_blocks_.data(), erased_blocks_.size());
    writer.Write("nand_programmed_count", static_cast<uint32_t>(programmed_sectors_.size()));
    for (const auto& [index, bytes] : programmed_sectors_) {
        writer.Write("nand_programmed_index", index);
        writer.WriteBytes("nand_programmed_data", bytes.data(), bytes.size());
    }
    writer.Write("nand_read_transfer", transfer_);
    writer.Write("nand_read_row", row_);
    writer.Write("nand_read_column", column_);
    writer.Write("nand_read_count", bytes_read_);
    writer.Write("nand_read_selected", page_selected_);
    writer.Write("nand_read_status_pending", status_pending_);
    writer.Write("nand_read_first_status", first_status_);
}

void DocG4NandRead::RestoreState(StateReader& reader) {
    reader.ReadBytes("nand_erased_blocks", erased_blocks_.data(), erased_blocks_.size());
    uint32_t count = 0;
    reader.Read("nand_programmed_count", count);
    if (count > kRowCount * kSectorsPerRow) {
        throw StateImageRejected("too many programmed DiskOnChip sectors");
    }
    programmed_sectors_.clear();
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t index = 0;
        reader.Read("nand_programmed_index", index);
        if (index >= kRowCount * kSectorsPerRow) {
            throw StateImageRejected("invalid programmed DiskOnChip sector");
        }
        auto [it, inserted] = programmed_sectors_.try_emplace(index);
        if (!inserted) throw StateImageRejected("duplicate programmed DiskOnChip sector");
        reader.ReadBytes("nand_programmed_data", it->second.data(), it->second.size());
    }
    reader.Read("nand_read_transfer", transfer_);
    reader.Read("nand_read_row", row_);
    reader.Read("nand_read_column", column_);
    reader.Read("nand_read_count", bytes_read_);
    reader.Read("nand_read_selected", page_selected_);
    reader.Read("nand_read_status_pending", status_pending_);
    reader.Read("nand_read_first_status", first_status_);
    if (!HasRawImage() && (count != 0 || AllowsWordReads() || transfer_ == Transfer::Hamming
        || std::any_of(erased_blocks_.begin(), erased_blocks_.end(), [](uint8_t byte) { return byte != 0; }))) {
        throw StateImageRejected("the DiskOnChip NAND backing is missing");
    }
    if (page_selected_) {
        LoadPage();
        CalculateSyndrome();
    } else {
        syndrome_.fill(0);
    }
}

void DocG4NandRead::LoadPage() {
    if (!raw_image_.empty()) {
        if (erased_blocks_[row_ / kRowsPerEraseBlock]) {
            page_.fill(0xFF);
        } else {
            const auto row = raw_image_.subspan(size_t{row_} * kRowBytes, kRowBytes);
            std::copy(row.begin(), row.end(), page_.begin());
        }
        const uint32_t first = static_cast<uint32_t>(size_t{row_} * kSectorsPerRow);
        for (auto it = programmed_sectors_.lower_bound(first);
             it != programmed_sectors_.end() && it->first < first + kSectorsPerRow; ++it) {
            std::copy(it->second.begin(), it->second.end(), page_.begin() + (it->first - first) * kSectorBytes);
        }
        return;
    }
    page_.fill(0xFF);
    if (row_ != 0) return;

    const auto parity = ComputeDocG4BchParity(std::span{page_}.first<kChipInfoBytes>());
    std::copy(parity.begin(), parity.end(), page_.begin() + kChipInfoBytes);
}

void DocG4NandRead::CalculateSyndrome() {
    syndrome_.fill(0);
    const size_t checked_bytes = transfer_ == Transfer::BchSector ? kSectorCheckedBytes : kChipInfoBytes;
    if ((transfer_ != Transfer::ChipInfo && transfer_ != Transfer::BchSector)
        || size_t{column_} + TransferBytes() > page_.size()) return;
    const auto data = std::span{page_}.subspan(column_, checked_bytes);
    syndrome_ = ComputeDocG4BchParity(data);
    for (size_t index = 0; index < syndrome_.size(); ++index) {
        syndrome_[index] ^= page_[column_ + checked_bytes + index];
    }
}

}
