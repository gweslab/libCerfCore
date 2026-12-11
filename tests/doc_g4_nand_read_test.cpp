#include "../src/peripherals/msystems_docg4/doc_g4_nand_read.h"
#include "../src/peripherals/msystems_docg4/doc_g4_nand_controller.h"
#include "../src/peripherals/msystems_docg4/doc_g4_nand_registers.h"

#include <array>
#include <cstdio>
#include <vector>

namespace {

bool TestControllerReadSequence(std::span<uint8_t> image, uint32_t address, uint16_t tail) {
    using cerfcore::DocG4NandRead;
    using namespace cerfcore::doc_g4_register;
    cerfcore::DocG4NandController controller;
    if (!controller.SetRawImage(image, {}) || !controller.Ready()
        || controller.Write(kFlashSequence, 0x03, 2, false)
        || !controller.Write(kEccConfiguration, 0x07, 2, true)
        || !controller.Write(kFlashSequence, 0x03, 2, true)
        || !controller.Write(kFlashCommand, 0x00, 2, true)) return false;
    for (size_t i = 0; i < 4; ++i) {
        if (!controller.Write(kFlashAddress, static_cast<uint8_t>(address >> (i * 8)), 2, true)) return false;
    }
    if (!controller.Write(kFlashCommand, 0x30, 2, true) || !controller.Ready()
        || !controller.Write(kEccReadControl, 0x820F, 2, true)
        || !controller.UsesDataLatch() || controller.Read(kReadLatch, 2, true)
        || controller.Read(kFlashArea, 2, true) != 0x71u) return false;
    for (size_t i = 0; i < DocG4NandRead::kSectorBytes - 2; i += 2) {
        if (!controller.Read(kFlashArea, 2, true)) return false;
    }
    return controller.Read(kReadLatch, 2, true) == tail
        && controller.Write(kDataEnd, 0, 2, true) && controller.Quiescent();
}

bool TestFullSectorRead() {
    using cerfcore::DocG4NandRead;
    constexpr uint32_t row = 0x282;
    constexpr size_t sector_in_row = 2;
    constexpr uint32_t address = (row << 16) | (sector_in_row * DocG4NandRead::kSectorBytes / 2);
    constexpr size_t start = row * DocG4NandRead::kRowBytes + sector_in_row * DocG4NandRead::kSectorBytes;
    const auto byte_at = [](size_t i) { return static_cast<uint8_t>(i * 37 + 11); };
    constexpr std::array<uint8_t, 7> parity = {0xBD, 0xC6, 0x12, 0xB9, 0xEB, 0xDA, 0x6D};
    std::vector<uint8_t> image(DocG4NandRead::kRawImageBytes, 0xFF);
    for (size_t i = 0; i < 520; ++i) image[start + i] = byte_at(i);
    for (size_t i = 0; i < parity.size(); ++i) image[start + 520 + i] = parity[i];
    image[start + 527] = 0x12;
    image[start + DocG4NandRead::kSectorBytes] = 0x42;
    if (!TestControllerReadSequence(image, address, 0x126D)) return false;

    DocG4NandRead read;
    size_t write_offset = 0;
    uint32_t write_size = 0;
    if (read.SetRawImage(std::span{image}.first(image.size() - 1)) || read.BeginSectorRead(true)
        || !read.SetRawImage(image, [&](size_t offset, uint32_t bytes) {
            write_offset = offset;
            write_size = bytes;
        }) || read.BeginSectorRead(true)
        || !read.SelectPage(address + 1) || read.BeginSectorRead(true)
        || !read.SelectPage(address) || !read.BeginSectorRead(true)
        || read.ReadData(4) || read.ReadData(2) != 0x71u || read.ReadLatchedTail()
        || read.AdvanceSectorRead(false)) return false;
    for (size_t i = 0; i < 520; i += 4) {
        const uint32_t expected = uint32_t{byte_at(i)} | (uint32_t{byte_at(i + 1)} << 8)
            | (uint32_t{byte_at(i + 2)} << 16) | (uint32_t{byte_at(i + 3)} << 24);
        if (read.ReadData(4) != expected) return false;
    }
    for (size_t i = 0; i < 6; ++i) {
        if (read.ReadData(1) != parity[i]) return false;
    }
    if (read.ReadData(2) || read.Complete() || read.ReadLatchedTail() != 0x126D
        || !read.Complete() || read.ReadLatchedTail() || read.ReadData(1) || read.BchError()) return false;
    if (!read.AdvanceSectorRead(false) || read.ReadData(2) != 0x51u || read.ReadData(2) != 0xFF42u) {
        return false;
    }
    for (size_t i = 2; i < 526; i += 2) {
        if (read.ReadData(2) != 0xFFFFu) return false;
    }
    if (read.ReadLatchedTail() != 0xFFFF || !read.Complete() || read.AdvanceSectorRead(false)) return false;

    // Corrupt two stored parity bits without changing the data.
    image[start + 522] ^= 0x04;
    image[start + 526] ^= 0x08;
    if (!read.SelectPage(address) || !read.BeginSectorRead(true) || read.ReadData(2) != 0x51u) return false;
    for (size_t i = 0; i < 526; i += 2) {
        if (!read.ReadData(2)) return false;
    }
    if (read.ReadLatchedTail() != 0x1265 || !read.Complete() || !read.BchError()
        || read.ReadSyndrome(1, 2) != 0x0400 || read.ReadSyndrome(6, 2) != 0x08
        || read.ReadSyndrome(7, 1)) return false;

    if (!read.SelectPage(address) || !read.BeginSectorRead(false) || read.ReadData(2) != 0x51u) return false;
    for (size_t i = 0; i < 526; i += 2) {
        const uint16_t expected = uint16_t(image[start + i] | (image[start + i + 1] << 8));
        if (read.ReadData(2) != expected) return false;
    }
    if (read.ReadLatchedTail() != 0x1265 || !read.Complete() || read.BchError()) return false;

    if (!read.SelectPage(address + 512 / 2) || !read.BeginRawRead() || read.ReadData(2) != 0x51u) {
        return false;
    }
    for (size_t i = 0; i < DocG4NandRead::kSpareBytes; i += 2) {
        const uint16_t expected = uint16_t(image[start + 512 + i] | (image[start + 513 + i] << 8));
        if (read.ReadData(2) != expected) return false;
    }
    if (!read.Complete() || read.BchError() || read.ReadLatchedTail() || read.ReadData(2)) return false;

    // An erased 7-byte OOB record has a computed Hamming parity of 0x31.
    for (size_t i = 0; i < DocG4NandRead::kSpareBytes; ++i) image[start + 512 + i] = 0xFF;
    const auto drain_hamming = [&read, address](uint16_t tail) {
        return read.SelectPage(address + 512 / 2) && read.BeginHammingRead()
            && !read.ReadHammingSyndrome() && read.ReadData(2) == 0x51u
            && read.ReadData(2) == 0xFFFFu && read.ReadData(2) == 0xFFFFu
            && read.ReadData(2) == 0xFFFFu && !read.ReadData(2) && read.ReadLatchedTail() == tail;
    };
    if (!drain_hamming(0xFFFF) || read.HammingPageWritten()
        || read.ReadHammingSyndrome() != 0xCE) return false;
    image[start + 519] = 0x31;
    image[start + 527] = 0x00;
    if (!drain_hamming(0x31FF) || !read.HammingPageWritten() || read.ReadHammingSyndrome() != 0) {
        return false;
    }

    constexpr uint32_t adjacent_row = row + DocG4NandRead::kRowsPerEraseBlock;
    const size_t adjacent_start = adjacent_row * DocG4NandRead::kRowBytes;
    image[adjacent_start] = 0x5A;
    image[adjacent_start + 1] = 0xA5;
    if (!read.EraseBlockForRow(row + 1)) return false;
    constexpr size_t block_bytes = DocG4NandRead::kRowsPerEraseBlock * DocG4NandRead::kRowBytes;
    if (write_offset != (row / DocG4NandRead::kRowsPerEraseBlock) * block_bytes ||
        write_size != block_bytes) return false;
    read.ResetController();
    if (!read.SelectPage(address) || !read.BeginRawRead() || read.ReadData(2) != 0x71u
        || read.ReadData(2) != 0xFFFFu || image[start] != 0xFFu) return false;
    if (!read.SelectPage(adjacent_row << 16) || !read.BeginRawRead() || read.ReadData(2) != 0x51u
        || read.ReadData(2) != 0xA55Au) return false;

    std::array<uint8_t, DocG4NandRead::kSectorBytes> program;
    program.fill(0xFF);
    program[0] = 0xF0;
    program[1] = 0x0F;
    if (read.ProgramSector(row, DocG4NandRead::kSectorsPerRow, program)
        || !read.ProgramSector(row, sector_in_row, program)) return false;
    if (write_offset != start || write_size != program.size()) return false;
    program[0] = 0xA5;
    program[1] = 0xFF;
    if (!read.ProgramSector(row, sector_in_row, program) || !read.SelectPage(address)
        || !read.BeginRawRead() || read.ReadData(2) != 0x51u || read.ReadData(2) != 0x0FA0u) return false;
    return read.EraseBlockForRow(row) && read.SelectPage(address) && read.BeginRawRead()
        && read.ReadData(2) == 0x51u && read.ReadData(2) == 0xFFFFu && image[start] == 0xFFu;
}

}

int main() {
    const std::array<uint8_t, 7> chip_info_parity = {0xBD, 0x90, 0x6E, 0xAE, 0x67, 0xC3, 0x69};
    cerfcore::DocG4NandRead read;
    if (!read.SelectPage(0) || !read.BeginChipInfoRead() || read.ReadData(2) != 0x71u) {
        std::fprintf(stderr, "G4 chip information read did not start\n");
        return 1;
    }
    for (uint16_t i = 0; i < cerfcore::DocG4NandRead::kChipInfoBytes; i += 2) {
        if (read.ReadData(2) != 0xFFFFu) {
            std::fprintf(stderr, "Incorrect G4 chip information data\n");
            return 1;
        }
    }
    for (uint8_t expected : chip_info_parity) {
        if (read.ReadData(1) != expected) {
            std::fprintf(stderr, "Incorrect G4 chip information parity\n");
            return 1;
        }
    }
    if (read.ReadData(1) != 0xFFu || !read.Complete() || read.BchError() || read.ReadData(1)) {
        std::fprintf(stderr, "G4 read completion or syndrome is incorrect\n");
        return 1;
    }

    std::array<uint8_t, 520> erased;
    erased.fill(0xFF);
    constexpr cerfcore::DocG4BchParity expected = {0x30, 0x8D, 0x03, 0xE4, 0x56, 0x38, 0x46};
    if (cerfcore::ComputeDocG4BchParity(erased) != expected) {
        std::fprintf(stderr, "G4 parity differs from the hardware erased-page vector\n");
        return 1;
    }
    if (!TestFullSectorRead()) {
        std::fprintf(stderr, "G4 raw data transfer, spare bytes, or syndrome is incorrect\n");
        return 1;
    }
    return 0;
}
