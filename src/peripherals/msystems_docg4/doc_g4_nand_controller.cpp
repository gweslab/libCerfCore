#include "doc_g4_nand_controller.h"

#include "doc_g4_nand_registers.h"
#include <cerfcore/core/byte_order.h>
#include <cerfcore/state/state_stream.h>

#include <algorithm>

namespace cerfcore {

using namespace doc_g4_register;

namespace {

constexpr uint32_t kRegisters = 0x1000;
constexpr uint32_t kHammingSyndrome = 0x1046;
constexpr uint32_t kBchSyndrome = 0x1048;
constexpr uint32_t kDataByte = 0x1052;
constexpr uint8_t kNandResetSequence = 0x00;
constexpr uint8_t kNandResetCommand = 0xFF;
constexpr uint8_t kReadPreparationSequence = 0x3A;
constexpr uint8_t kReadPreparationCommand = 0xA3;
constexpr uint8_t kPageReadSequence = 0x03;
constexpr uint8_t kPageReadCommand = 0x00;
constexpr uint8_t kPageReadConfirm = 0x30;
constexpr uint8_t kCacheReadSequence = 0x0E;
constexpr uint8_t kCacheReadCommand = 0x31;
constexpr uint8_t kCacheReadLastSequence = 0x12;
constexpr uint8_t kCacheReadLastCommand = 0x3F;
constexpr uint8_t kRandomReadSequence = 0x09;
constexpr uint8_t kRandomReadCommand = 0x05;
constexpr uint8_t kRandomReadConfirm = 0xE0;
constexpr uint8_t kEraseSequence = 0x24;
constexpr uint8_t kEraseCommand = 0x60;
constexpr uint8_t kEraseConfirm = 0xD0;
constexpr uint8_t kProgramSequence = 0x16;
constexpr uint8_t kProgramCommand = 0x80;
constexpr uint8_t kProgramRandomSequence = 0x1A;
constexpr uint8_t kProgramRandomCommand = 0x85;
constexpr uint8_t kProgramFinalSequence = 0x1E;
constexpr uint8_t kProgramFinalCommand = 0x10;
constexpr uint8_t kProgramCacheSequence = 0x21;
constexpr uint8_t kProgramCacheCommand = 0x15;
constexpr uint8_t kProgramReliableSequence = 0x3F;
constexpr uint8_t kProgramReliableCommand = 0xA4;
constexpr uint16_t kProgramBchControl = 0x320F;
constexpr uint16_t kProgramRawControl = 0x020F;
constexpr size_t kMainBytes = DocG4NandRead::kSectorBytes - DocG4NandRead::kSpareBytes;
constexpr size_t kProgramHammingBytes = 7;
constexpr size_t kProgramBchBytes = kMainBytes + kProgramHammingBytes + 1;
constexpr uint8_t kStatusSequence = 0x29;
constexpr uint8_t kStatusCommand = 0x70;
constexpr uint16_t kProgramStatusPrefix = 0x51;
constexpr uint16_t kProgramStatusSuccess = 0xE0;
constexpr uint8_t kBchError = 0x80;
constexpr uint8_t kEccPageWritten = 0x20;
constexpr uint16_t kBchRead = 0x9000;
constexpr uint8_t kPageAddressCycles = 4;
constexpr uint8_t kColumnAddressCycles = 2;
constexpr uint8_t kEraseAddressCycles = 2;
constexpr uint16_t kStatusRead = 0x8004;
constexpr uint8_t kEccEnable = 0x07;
constexpr uint16_t kChipInfoRead = kBchRead
    | static_cast<uint16_t>(DocG4NandRead::kChipInfoBytes + DocG4BchParity{}.size());
constexpr uint16_t kSectorBchRead = 0xB20F;
constexpr uint16_t kSectorRawRead = 0x820F;
constexpr uint16_t kRawRead = 0x8000 | DocG4NandRead::kSpareBytes;
constexpr uint16_t kSpareHammingRead = 0xA008;

}

bool DocG4NandController::NandIdle() const {
    return nand_phase_ == NandPhase::Idle && nand_read_setup_ == NandReadSetup::Default;
}

bool DocG4NandController::Quiescent() const {
    return NandIdle() || nand_phase_ == NandPhase::PageReadEnded;
}

void DocG4NandController::ResetSequence() {
    nand_phase_ = NandPhase::Idle;
    nand_read_setup_ = NandReadSetup::Default;
    nand_address_ = 0;
    nand_address_cycles_ = 0;
    nand_read_.ResetTransfer();
    cache_next_row_ = DocG4NandRead::kRowCount;
    cache_fetched_row_ = 0;
    cache_read_started_ = 0;
    program_buffered_mask_ = 0;
    program_count_ = 0;
    program_reliable_ = 0;
}

bool DocG4NandController::SelectNandSequence(uint16_t value) {
    switch (value) {
        case kNandResetSequence:
            nand_phase_ = NandPhase::ResetSelected;
            return true;
        case kReadPreparationSequence:
            if (!NandIdle()) return false;
            nand_phase_ = NandPhase::ReadPreparationSelected;
            return true;
        case kPageReadSequence:
            if (nand_phase_ != NandPhase::Idle) return false;
            nand_phase_ = NandPhase::PageReadSelected;
            return true;
        case kCacheReadSequence:
        case kCacheReadLastSequence:
            if (cache_next_row_ >= DocG4NandRead::kRowCount
                || (nand_phase_ != NandPhase::CacheReadIdle && nand_phase_ != NandPhase::PageReadEnded)) return false;
            nand_phase_ = value == kCacheReadSequence ? NandPhase::CacheReadSelected
                                                     : NandPhase::CacheReadLastSelected;
            return true;
        case kRandomReadSequence:
            if (nand_phase_ != NandPhase::CacheReadColumnReady) return false;
            nand_phase_ = NandPhase::CacheReadColumnSelected;
            return true;
        case kEraseSequence:
            if (nand_phase_ != NandPhase::Idle || !nand_read_.HasRawImage()) return false;
            nand_phase_ = NandPhase::EraseSelected;
            return true;
        case kStatusSequence:
            if (nand_phase_ != NandPhase::OperationComplete) return false;
            nand_phase_ = NandPhase::StatusSelected;
            return true;
        case kProgramSequence:
            if (!NandIdle() || !nand_read_.HasRawImage()) return false;
            nand_phase_ = NandPhase::ProgramSelected;
            return true;
        case kProgramReliableSequence:
            if (!NandIdle() || !nand_read_.HasRawImage()) return false;
            nand_phase_ = NandPhase::ProgramReliableSelected;
            return true;
        case kProgramRandomSequence:
            if (nand_phase_ != NandPhase::ProgramBuffered) return false;
            nand_phase_ = NandPhase::ProgramRandomSelected;
            return true;
        case kProgramCacheSequence:
        case kProgramFinalSequence:
            if (nand_phase_ != NandPhase::ProgramBuffered) return false;
            nand_phase_ = value == kProgramCacheSequence ? NandPhase::ProgramCacheSelected
                                                        : NandPhase::ProgramFinalSelected;
            return true;
        default:
            return false;
    }
}

bool DocG4NandController::ExecuteNandCommand(uint16_t value) {
    switch (nand_phase_) {
        case NandPhase::ResetSelected:
            if (value != kNandResetCommand) return false;
            ResetSequence();
            return true;
        case NandPhase::ReadPreparationSelected:
            if (value != kReadPreparationCommand) return false;
            nand_read_setup_ = NandReadSetup::Prepared;
            nand_phase_ = NandPhase::Idle;
            return true;
        case NandPhase::PageReadSelected:
            if (value != kPageReadCommand) return false;
            nand_phase_ = NandPhase::PageReadAddress;
            nand_address_ = 0;
            nand_address_cycles_ = 0;
            return true;
        case NandPhase::PageReadAddress:
            if (value != kPageReadConfirm || nand_address_cycles_ != kPageAddressCycles
                || (!nand_read_.HasRawImage()
                    && (nand_read_setup_ != NandReadSetup::Prepared || nand_address_ != 0))
                || !nand_read_.SelectPage(nand_address_)) return false;
            nand_phase_ = NandPhase::PageReadReady;
            return true;
        case NandPhase::CacheReadSelected:
        case NandPhase::CacheReadLastSelected: {
            const bool last = nand_phase_ == NandPhase::CacheReadLastSelected;
            if (value != (last ? kCacheReadLastCommand : kCacheReadCommand)) return false;
            cache_fetched_row_ = static_cast<uint16_t>(cache_next_row_);
            if (last) cache_next_row_ = DocG4NandRead::kRowCount;
            else cache_next_row_ += nand_read_setup_ == NandReadSetup::Prepared ? 2 : 1;
            nand_phase_ = NandPhase::CacheReadFetched;
            return true;
        }
        case NandPhase::CacheReadColumnSelected:
            if (value != kRandomReadCommand) return false;
            nand_address_ = 0;
            nand_address_cycles_ = 0;
            nand_phase_ = NandPhase::CacheReadColumnAddress;
            return true;
        case NandPhase::CacheReadColumnAddress:
            if (value != kRandomReadConfirm || nand_address_cycles_ != kColumnAddressCycles
                || !nand_read_.SelectPage((uint32_t{cache_fetched_row_} << 16) | nand_address_)) return false;
            nand_phase_ = NandPhase::PageReadReady;
            return true;
        case NandPhase::EraseSelected:
            if (value != kEraseCommand) return false;
            nand_phase_ = NandPhase::EraseAddress;
            nand_address_ = 0;
            nand_address_cycles_ = 0;
            return true;
        case NandPhase::EraseAddress:
            if (value != kEraseConfirm || nand_address_cycles_ != kEraseAddressCycles
                || !nand_read_.EraseBlockForRow(static_cast<uint16_t>(nand_address_))) return false;
            nand_phase_ = NandPhase::OperationComplete;
            return true;
        case NandPhase::StatusSelected:
            if (value != kStatusCommand) return false;
            nand_phase_ = NandPhase::StatusReady;
            return true;
        case NandPhase::ProgramSelected:
        case NandPhase::ProgramRandomSelected: {
            const bool random = nand_phase_ == NandPhase::ProgramRandomSelected;
            if (value != (random ? kProgramRandomCommand : kProgramCommand)) return false;
            nand_phase_ = random ? NandPhase::ProgramRandomAddress : NandPhase::ProgramAddress;
            nand_address_ = 0;
            nand_address_cycles_ = 0;
            return true;
        }
        case NandPhase::ProgramReliableSelected:
            if (value != kProgramReliableCommand) return false;
            program_reliable_ = 1;
            nand_phase_ = NandPhase::Idle;
            return true;
        case NandPhase::ProgramCacheSelected:
        case NandPhase::ProgramFinalSelected: {
            const bool cache = nand_phase_ == NandPhase::ProgramCacheSelected;
            if (value != (cache ? kProgramCacheCommand : kProgramFinalCommand)
                || !CommitProgram()) return false;
            const auto reliable = program_reliable_;
            ResetSequence();
            if (cache) program_reliable_ = reliable;
            else nand_phase_ = NandPhase::OperationComplete;
            return true;
        }
        default:
            return false;
    }
}

bool DocG4NandController::BeginProgram(uint16_t control) {
    const bool random = nand_phase_ == NandPhase::ProgramRandomAddress;
    if ((!random && nand_phase_ != NandPhase::ProgramAddress)
        || nand_address_cycles_ != (random ? kColumnAddressCycles : kPageAddressCycles)
        || (control != kProgramBchControl && control != kProgramRawControl)) return false;
    const size_t column = size_t{static_cast<uint16_t>(nand_address_)} * 2;
    const size_t subpage = column / DocG4NandRead::kSectorBytes;
    if (column % DocG4NandRead::kSectorBytes != 0 || subpage >= DocG4NandRead::kSectorsPerRow
        || (program_buffered_mask_ & (1u << subpage))) return false;
    if (!random) {
        const auto row = static_cast<uint16_t>(nand_address_ >> 16);
        // Reliable programming uses a pair of physical rows. Only the
        // even row holds data that the host can reliably read back.
        if (program_reliable_ && (row & 1u)) return false;
        program_row_ = row;
    }
    program_subpage_ = static_cast<uint8_t>(subpage);
    program_count_ = 0;
    program_ecc_ = control == kProgramBchControl;
    nand_phase_ = NandPhase::ProgramWriting;
    return true;
}

bool DocG4NandController::WriteProgramData(uint32_t offset, uint32_t value, size_t width) {
    if (nand_phase_ != NandPhase::ProgramWriting) return false;
    if (offset == kDataByte) {
        if (width > 2 || value > 0xFF) return false;
        width = 1;
    } else if (offset < kFlashArea || offset + width > kRegisters || width < 2) {
        return false;
    }
    if (program_count_ + width > DocG4NandRead::kSectorBytes) return false;
    const size_t bytes = size_t{program_subpage_} * DocG4NandRead::kSectorBytes;
    cerf::le::PutN(program_buffer_.data() + bytes + program_count_, value, width);
    program_count_ += static_cast<uint16_t>(width);
    return true;
}

bool DocG4NandController::CommitProgram() {
    if (!nand_read_.HasRawImage() || program_buffered_mask_ == 0) return false;
    for (size_t subpage = 0; subpage < DocG4NandRead::kSectorsPerRow; ++subpage) {
        if ((program_buffered_mask_ & (1u << subpage)) == 0) continue;
        const auto bytes = std::span<const uint8_t, DocG4NandRead::kSectorBytes>{
            program_buffer_.data() + subpage * DocG4NandRead::kSectorBytes,
            DocG4NandRead::kSectorBytes};
        if (!nand_read_.ProgramSector(program_row_, subpage, bytes)) return false;
    }
    return true;
}

bool DocG4NandController::Ready() const {
    return Quiescent() || nand_phase_ == NandPhase::PageReadReady || nand_phase_ == NandPhase::OperationComplete
        || nand_phase_ == NandPhase::CacheReadFetched
        || (nand_phase_ == NandPhase::ProgramAddress && nand_address_cycles_ == kPageAddressCycles);
}

bool DocG4NandController::UsesDataLatch() const {
    return nand_phase_ == NandPhase::PageReading && nand_read_.HasLatchedTail();
}

void DocG4NandController::ResetController() {
    ResetSequence();
    ecc_enable_ = 0;
    nand_read_.ResetController();
}

std::optional<uint32_t> DocG4NandController::Read(uint32_t offset, size_t width, bool flash_enabled) {
    if (width == 2 && offset >= kFlashArea && offset + width <= kRegisters) {
        if (nand_phase_ == NandPhase::StatusReading) {
            nand_phase_ = NandPhase::StatusData;
            return kProgramStatusPrefix;
        }
        if (nand_phase_ == NandPhase::StatusData) {
            nand_phase_ = NandPhase::StatusTail;
            return kProgramStatusSuccess;
        }
    }
    if (width == 2 && offset == kReadLatch && nand_phase_ == NandPhase::StatusTail) {
        nand_phase_ = NandPhase::StatusEnded;
        return kProgramStatusSuccess;
    }
    if (nand_phase_ == NandPhase::ProgramWriting && program_ecc_ && width <= 2) {
        const uint8_t* data = program_buffer_.data() + size_t{program_subpage_} * DocG4NandRead::kSectorBytes;
        if (offset == kHammingSyndrome && program_count_ == kMainBytes + kProgramHammingBytes) {
            return ComputeDocG4HammingParity(
                std::span<const uint8_t, kProgramHammingBytes>{data + kMainBytes, kProgramHammingBytes});
        }
        if (offset >= kBchSyndrome && offset < kBchSyndrome + DocG4BchParity{}.size()
            && program_count_ == kProgramBchBytes) {
            const auto parity = ComputeDocG4BchParity(std::span<const uint8_t>{data, kProgramBchBytes});
            const size_t index = offset - kBchSyndrome;
            return static_cast<uint32_t>(cerf::le::UN(parity.data() + index, std::min(width, parity.size() - index)));
        }
    }
    if (offset == kEccConfiguration && width <= 2 && flash_enabled && NandIdle()) {
        return ecc_enable_;
    }
    if (nand_phase_ == NandPhase::PageReading) {
        if (offset >= kFlashArea && offset + width <= kRegisters
            && (width == 2 || (width == 4 && nand_read_.AllowsWordReads()))) {
            if (const auto value = nand_read_.ReadData(width)) return *value;
        }
        if (offset == kReadLatch && width == 2 && nand_read_.HasLatchedTail()) {
            if (const auto tail = nand_read_.ReadLatchedTail()) return *tail;
            return std::nullopt;
        }
        if (offset == kDataByte && width <= 2) {
            if (const auto value = nand_read_.ReadData(1)) return *value;
        }
        if (nand_read_.Complete()) {
            if (offset == kEccConfiguration && width <= 2) {
                return ecc_enable_ | (nand_read_.BchError() ? kBchError : 0)
                    | (nand_read_.HammingPageWritten() ? kEccPageWritten : 0);
            }
            if (offset == kHammingSyndrome && width <= 2) {
                if (const auto value = nand_read_.ReadHammingSyndrome()) return *value;
            }
            if (offset >= kBchSyndrome && offset < kBchSyndrome + DocG4BchParity{}.size() && width <= 2) {
                if (const auto value = nand_read_.ReadSyndrome(offset - kBchSyndrome, width)) return *value;
            }
        }
    }
    return std::nullopt;
}

bool DocG4NandController::Write(uint32_t offset, uint16_t value, uint32_t width, bool flash_enabled) {
    const auto low = static_cast<uint8_t>(value);
    switch (offset) {
    case kFlashSequence:
        if (width == 2 && flash_enabled && SelectNandSequence(value)) return true;
        break;
    case kFlashCommand:
        if (width == 2 && flash_enabled && ExecuteNandCommand(value)) return true;
        break;
    case kFlashAddress:
        if (flash_enabled && value == low) {
            if ((width == 2 && (nand_phase_ == NandPhase::PageReadAddress
                               || nand_phase_ == NandPhase::ProgramAddress)
                 && nand_address_cycles_ < kPageAddressCycles)
                || (nand_phase_ == NandPhase::EraseAddress && nand_address_cycles_ < kEraseAddressCycles)
                || ((nand_phase_ == NandPhase::ProgramRandomAddress || nand_phase_ == NandPhase::CacheReadColumnAddress)
                    && nand_address_cycles_ < kColumnAddressCycles)) {
                nand_address_ |= uint32_t{low} << (8 * nand_address_cycles_);
                ++nand_address_cycles_;
                return true;
            }
        }
        break;
    case kEccConfiguration:
        if (width == 2 && flash_enabled && NandIdle() && value == kEccEnable) {
            ecc_enable_ = low;
            return true;
        }
        break;
    case kEccReadControl:
        if (width == 2 && value == kStatusRead && nand_phase_ == NandPhase::StatusReady) {
            nand_phase_ = NandPhase::StatusReading;
            return true;
        }
        if (width == 2 && BeginProgram(value)) return true;
        if (width == 2 && nand_phase_ == NandPhase::PageReading
            && (value == kSectorBchRead || value == kSectorRawRead)
            && nand_read_.AdvanceSectorRead(value == kSectorBchRead)) return true;
        if (width == 2 && nand_phase_ == NandPhase::PageReadReady && ecc_enable_ == kEccEnable
            && ((value == kChipInfoRead && nand_read_.BeginChipInfoRead())
                || (value == kSectorBchRead && nand_read_.BeginSectorRead(true))
                || (value == kSectorRawRead && nand_read_.BeginSectorRead(false))
                || (value == kRawRead && nand_read_.BeginRawRead())
                || (value == kSpareHammingRead && nand_read_.BeginHammingRead()))) {
            nand_phase_ = NandPhase::PageReading;
            return true;
        }
        break;
    case kDataEnd:
        if (width == 2 && value == 0 && nand_read_.HasRawImage()) {
            if (nand_phase_ == NandPhase::PageReadReady && !cache_read_started_) {
                cache_next_row_ = nand_address_ >> 16;
                cache_read_started_ = 1;
                nand_phase_ = NandPhase::CacheReadIdle;
                return true;
            }
            if (nand_phase_ == NandPhase::CacheReadFetched) {
                nand_phase_ = NandPhase::CacheReadColumnReady;
                return true;
            }
        }
        if (width == 2 && value == 0 && nand_phase_ == NandPhase::StatusEnded) {
            ResetSequence();
            return true;
        }
        if (width == 2 && value == 0 && nand_phase_ == NandPhase::ProgramWriting
            && program_count_ == DocG4NandRead::kSectorBytes) {
            program_buffered_mask_ |= static_cast<uint8_t>(1u << program_subpage_);
            nand_phase_ = NandPhase::ProgramBuffered;
            return true;
        }
        if (width == 2 && value == 0 && nand_phase_ == NandPhase::PageReading && nand_read_.Complete()) {
            nand_phase_ = NandPhase::PageReadEnded;
            return true;
        }
        break;
    default:
        break;
    }
    return false;
}

void DocG4NandController::SaveState(StateWriter& w) const {
    w.Write("nand_phase", nand_phase_);
    w.Write("nand_read_setup", nand_read_setup_);
    w.Write("nand_address", nand_address_);
    w.Write("nand_address_cycles", nand_address_cycles_);
    w.Write("ecc_enable", ecc_enable_);
    w.Write("cache_next_row", cache_next_row_);
    w.Write("cache_fetched_row", cache_fetched_row_);
    w.Write("cache_read_started", cache_read_started_);
    w.Write("program_row", program_row_);
    w.Write("program_subpage", program_subpage_);
    w.Write("program_count", program_count_);
    w.Write("program_buffered_mask", program_buffered_mask_);
    w.Write("program_ecc", program_ecc_);
    w.Write("program_reliable", program_reliable_);
    w.WriteBytes("program_buffer", program_buffer_.data(), program_buffer_.size());
    nand_read_.SaveState(w);
}

void DocG4NandController::RestoreState(StateReader& r) {
    r.Read("nand_phase", nand_phase_);
    r.Read("nand_read_setup", nand_read_setup_);
    r.Read("nand_address", nand_address_);
    r.Read("nand_address_cycles", nand_address_cycles_);
    r.Read("ecc_enable", ecc_enable_);
    r.Read("cache_next_row", cache_next_row_);
    r.Read("cache_fetched_row", cache_fetched_row_);
    r.Read("cache_read_started", cache_read_started_);
    r.Read("program_row", program_row_);
    r.Read("program_subpage", program_subpage_);
    r.Read("program_count", program_count_);
    r.Read("program_buffered_mask", program_buffered_mask_);
    r.Read("program_ecc", program_ecc_);
    r.Read("program_reliable", program_reliable_);
    r.ReadBytes("program_buffer", program_buffer_.data(), program_buffer_.size());
    if (program_subpage_ >= DocG4NandRead::kSectorsPerRow || program_count_ > DocG4NandRead::kSectorBytes
        || program_buffered_mask_ >= (1u << DocG4NandRead::kSectorsPerRow)) {
        throw StateImageRejected("invalid DiskOnChip program buffer state");
    }
    nand_read_.RestoreState(r);
}

}
