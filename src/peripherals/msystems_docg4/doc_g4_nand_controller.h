#pragma once

#include "doc_g4_nand_read.h"

#include <utility>

namespace cerfcore {

class DocG4NandController {
public:
    bool SetRawImage(std::span<uint8_t> image, DocG4NandRead::Persist persist) {
        return nand_read_.SetRawImage(image, std::move(persist));
    }
    bool Quiescent() const;
    bool Ready() const;
    bool UsesDataLatch() const;
    void ResetSequence();
    void ResetController();
    bool WriteProgramData(uint32_t offset, uint32_t value, size_t width);
    std::optional<uint32_t> Read(uint32_t offset, size_t width, bool flash_enabled);
    bool Write(uint32_t offset, uint16_t value, uint32_t width, bool flash_enabled);
    void SaveState(StateWriter& writer) const;
    void RestoreState(StateReader& reader);

private:
    enum class NandPhase : uint8_t {
        Idle,
        ResetSelected,
        ReadPreparationSelected,
        PageReadSelected,
        PageReadAddress,
        PageReadReady,
        PageReading,
        PageReadEnded,
        EraseSelected,
        EraseAddress,
        OperationComplete,
        StatusSelected,
        StatusReady,
        StatusReading,
        StatusData,
        StatusTail,
        StatusEnded,
        ProgramSelected,
        ProgramAddress,
        ProgramRandomSelected,
        ProgramRandomAddress,
        ProgramWriting,
        ProgramBuffered,
        ProgramCacheSelected,
        ProgramFinalSelected,
        ProgramReliableSelected,
        CacheReadIdle,
        CacheReadSelected,
        CacheReadLastSelected,
        CacheReadFetched,
        CacheReadColumnReady,
        CacheReadColumnSelected,
        CacheReadColumnAddress,
    };

    enum class NandReadSetup : uint8_t {
        Default,
        Prepared,
    };

    bool NandIdle() const;
    bool SelectNandSequence(uint16_t value);
    bool ExecuteNandCommand(uint16_t value);
    bool BeginProgram(uint16_t control);
    bool CommitProgram();

    NandPhase nand_phase_ = NandPhase::Idle;
    NandReadSetup nand_read_setup_ = NandReadSetup::Default;
    uint32_t nand_address_ = 0;
    uint8_t nand_address_cycles_ = 0;
    uint8_t ecc_enable_ = 0;
    uint32_t cache_next_row_ = DocG4NandRead::kRowCount;
    uint16_t cache_fetched_row_ = 0;
    uint8_t cache_read_started_ = 0;
    uint16_t program_row_ = 0;
    uint16_t program_count_ = 0;
    uint8_t program_subpage_ = 0;
    uint8_t program_buffered_mask_ = 0;
    uint8_t program_ecc_ = 0;
    uint8_t program_reliable_ = 0;
    std::array<uint8_t, DocG4NandRead::kRowBytes> program_buffer_{};
    DocG4NandRead nand_read_;
};

}
