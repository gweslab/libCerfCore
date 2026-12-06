#pragma once

#include "doc_g4_bch.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>

namespace cerfcore {

class StateWriter;
class StateReader;

uint8_t ComputeDocG4HammingParity(std::span<const uint8_t, 7> data);

class DocG4NandRead {
public:
    static constexpr uint16_t kChipInfoBytes = 32;
    static constexpr size_t kSpareBytes = 16;
    static constexpr size_t kSectorBytes = 512 + kSpareBytes;
    static constexpr size_t kSectorsPerRow = 4;
    static constexpr size_t kRowBytes = kSectorsPerRow * kSectorBytes;
    static constexpr size_t kRowCount = 1u << 16;
    static constexpr size_t kRowsPerEraseBlock = 128;
    static constexpr size_t kRawImageBytes = kRowCount * kRowBytes;

    // The backing image contains main and spare bytes, interleaved by sector.
    bool SetRawImage(std::span<const uint8_t> image);
    bool HasRawImage() const { return !raw_image_.empty(); }
    bool EraseBlockForRow(uint16_t row);
    bool ProgramSector(uint16_t row, size_t subpage, std::span<const uint8_t, kSectorBytes> data);
    bool SelectPage(uint32_t address);
    bool BeginChipInfoRead();
    bool BeginSectorRead(bool bch);
    bool AdvanceSectorRead(bool bch);
    bool BeginRawRead();
    bool BeginHammingRead();
    std::optional<uint32_t> ReadData(size_t width);
    std::optional<uint16_t> ReadLatchedTail();
    bool HasLatchedTail() const;
    bool AllowsWordReads() const;
    std::optional<uint8_t> ReadHammingSyndrome() const;
    bool HammingPageWritten() const;
    bool Complete() const;
    bool BchError() const;
    std::optional<uint16_t> ReadSyndrome(size_t index, size_t width) const;
    void ResetTransfer();
    void ResetController();
    void SaveState(StateWriter& writer) const;
    void RestoreState(StateReader& reader);

private:
    enum class Transfer : uint8_t { None, ChipInfo, BchSector, Raw, RawSector, Hamming };

    void LoadPage();
    void CalculateSyndrome();
    void BeginRead(Transfer transfer);
    size_t TransferBytes() const;
    bool ReadingSector() const;

    std::span<const uint8_t> raw_image_;
    std::array<uint8_t, kRowCount / kRowsPerEraseBlock> erased_blocks_{};
    std::map<uint32_t, std::array<uint8_t, kSectorBytes>> programmed_sectors_;
    std::array<uint8_t, kRowBytes> page_{};
    DocG4BchParity syndrome_{};
    Transfer transfer_ = Transfer::None;
    uint16_t row_ = 0;
    uint16_t column_ = 0;
    uint16_t bytes_read_ = 0;
    uint8_t page_selected_ = 0;
    uint8_t status_pending_ = 0;
    uint8_t first_status_ = 1;
};

}
