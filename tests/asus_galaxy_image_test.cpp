#include "../src/boot/asus_galaxy_image.h"
#include "../src/boot/ce_imgfs_walker.h"
#include "../src/boot/rom_record_layout.h"
#include <cerfcore/core/byte_order.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <span>
#include <string>
#include <vector>

namespace {

namespace ri = cerfcore::cerf::rom_image_parse;
namespace le = cerfcore::cerf::le;
namespace imgfs = cerfcore::cerf::ce_imgfs_walker;

constexpr size_t kDisk = 0x80804;
constexpr size_t kOs = kDisk + 0x400;
constexpr size_t kImgfs = kDisk + 0x1800;

void Seal(std::vector<uint8_t>& image, size_t offset, size_t size) {
    le::Put32(image.data() + offset + size - 4, 0);
    uint64_t sum = 0;
    uint64_t weighted = 0;
    for (size_t i = 0; i < size; ++i) {
        sum += image[offset + i];
        weighted += uint64_t(image[offset + i]) * (size - i);
    }
    le::Put32(image.data() + offset + size - 4,
              uint32_t((weighted % 65521) << 16) | uint32_t(sum % 65521));
}

std::vector<uint8_t> Encode(std::vector<uint8_t> image) {
    Seal(image, 4, 0x800);
    Seal(image, 0x804, 0x80000);
    Seal(image, kDisk, image.size() - kDisk);
    constexpr std::array<uint8_t, 4> key = {0xDF, 0xC0, 0x7B, 0xA8};
    for (size_t i = 0; i < image.size(); ++i) image[i] ^= key[i % key.size()];
    return image;
}

std::vector<uint8_t> Fixture(bool compressed) {
    std::vector<uint8_t> image(kDisk + 0x1C00, 0);
    le::Put32(image.data(), 0x409);
    le::Put32(image.data() + 4, 0xEA000006);
    std::memcpy(image.data() + 8, "iplGalaxyG4", 11);
    uint8_t* disk = image.data() + kDisk;
    le::Put16(disk + 0x1FE, 0xAA55);
    std::memcpy(disk + 0x200, "MSFLSH50", 8);
    disk[0x1BE + 4] = 0x23;
    le::Put32(disk + 0x1BE + 8, 2);
    le::Put32(disk + 0x1BE + 12, 10);
    disk[0x1CE + 4] = 0x25;
    le::Put32(disk + 0x1CE + 8, 12);
    le::Put32(disk + 0x1CE + 12, 2);
    std::memcpy(image.data() + kImgfs, cerfcore::kImgfsUuid, sizeof(cerfcore::kImgfsUuid));
    le::Put32(image.data() + kImgfs + cerfcore::kImgfsSbOffVersion, 1);
    le::Put32(image.data() + kImgfs + cerfcore::kImgfsSbOffDirBlockSectors, 1);
    le::Put32(image.data() + kImgfs + cerfcore::kImgfsSbOffRuns, 1);
    le::Put32(image.data() + kImgfs + cerfcore::kImgfsSbOffChunksPerSector, 8);
    le::Put32(image.data() + kImgfs + cerfcore::kImgfsSbOffDataBlockBytes, 0x1000);
    le::Put32(image.data() + kImgfs + cerfcore::kImgfsSbOffDirentSize, 0x34);
    le::Put32(image.data() + kImgfs + cerfcore::kImgfsSbOffFirstDirBlock, 0x200);
    uint8_t* os = image.data() + kOs;
    le::Put32(os + 0x30, 5);
    le::Put32(os + 0x34, 0x48);
    le::Put32(os + 0x38, 1);
    le::Put32(os + 0x3C, 0x1000);
    std::memcpy(os + 0x40, "SRPX", 4);
    if (compressed) {
        constexpr uint8_t block[] = {
            0x00, 0x00, 0x00, 0x41, 0x00, 0x07, 0x00, 0xFF, 0x26,
            'E', 'C', 'E', 'C', 0x00, 0x07, 0x00, 0xFF, 0xB8, 0x0F
        };
        le::Put16(os + 0x44, uint16_t(sizeof(block)));
        std::memcpy(os + 0x48, block, sizeof(block));
    } else {
        le::Put16(os + 0x44, 0x1000);
        std::memcpy(os + 0x48 + 0x40, "ECEC", 4);
    }
    return image;
}

void Check(bool result, const char* name, int& failures) {
    if (result) return;
    std::printf("FAIL %s\n", name);
    ++failures;
}

void Reject(const std::vector<uint8_t>& input, const char* reason, int& failures) {
    ri::AsusGalaxyImage result;
    result.ipl = {7, 8};
    result.storage = {1, 2, 3};
    result.xip = {4, 5};
    result.imgfs_offset = 6;
    std::string error;
    Check(!ri::DecodeAsusGalaxyCap(input, result, error), reason, failures);
    Check(error.find(reason) != std::string::npos, "failure reason", failures);
    Check(result.ipl == std::vector<uint8_t>({7, 8})
          && result.storage == std::vector<uint8_t>({1, 2, 3})
          && result.xip == std::vector<uint8_t>({4, 5}) && result.imgfs_offset == 6,
          "failed decode leaves output unchanged", failures);
}

}

int main() {
    int failures = 0;
    for (bool compressed : {false, true}) {
        const auto fixture = Fixture(compressed);
        const auto raw = Encode(fixture);
        const auto original = raw;
        ri::AsusGalaxyImage result;
        std::string error = "old error";
        Check(ri::IsAsusGalaxyCap(raw), "CAP detection", failures);
        Check(ri::DecodeAsusGalaxyCap(raw, result, error), "CAP decode", failures);
        Check(error.empty(), "successful decode clears error", failures);
        Check(result.ipl == std::vector<uint8_t>(fixture.begin() + 4, fixture.begin() + 0x804),
              "decoded IPL with updater checksum cleared", failures);
        Check(result.xip.size() == 0x1000 && result.imgfs_offset == 0x1800
                  && result.imgfs_end == 0x1C00,
              "decoded extents", failures);
        if (result.xip.size() == 0x1000) {
            std::vector<uint8_t> expected(0x1000, 0);
            std::memcpy(expected.data() + 0x40, "ECEC", 4);
            Check(result.xip == expected, "stored and XPRESS block bytes", failures);
        }
        if (!result.storage.empty()) {
            Check(le::U32(result.storage.data(), result.storage.size() - 4) == 0,
                  "bootloader clears storage checksum", failures);
            std::vector<uint8_t> stored_xip;
            Check(ri::DecodeAsusGalaxyStorageXip(result.storage, stored_xip) && stored_xip == result.xip,
                  "storage OS partition decodes without the CAP", failures);
            result.storage[0x1FE] = 0;
            Check(!ri::DecodeAsusGalaxyStorageXip(result.storage, stored_xip) && stored_xip == result.xip,
                  "invalid storage partition table leaves the kernel untouched", failures);
        }
        Check(raw == original, "original package preserved", failures);
    }
    {
        auto image = Fixture(false);
        const auto compressed = Fixture(true);
        const auto compressed_size = le::U16(compressed.data() + kOs, 0x44);
        le::Put32(image.data() + kOs + 0x38, 2);
        le::Put16(image.data() + kOs + 0x46, compressed_size);
        std::copy_n(compressed.data() + kOs + 0x48, compressed_size,
                    image.data() + kOs + 0x1048);
        ri::AsusGalaxyImage result;
        std::string error;
        Check(ri::DecodeAsusGalaxyCap(Encode(image), result, error),
              "mixed stored and XPRESS blocks", failures);
        std::vector<uint8_t> expected(0x2000, 0);
        std::memcpy(expected.data() + 0x40, "ECEC", 4);
        std::memcpy(expected.data() + 0x1040, "ECEC", 4);
        Check(result.xip == expected, "block table and concatenation", failures);
    }
    {
        auto image = Fixture(false);
        const size_t next_partition = image.size();
        image.resize(next_partition + 0x200, 0);
        image[kDisk + 0x1DE + 4] = 0x04;
        le::Put32(image.data() + kDisk + 0x1DE + 8, 14);
        le::Put32(image.data() + kDisk + 0x1DE + 12, 1);
        for (size_t directory : {kImgfs + 0x200, next_partition}) {
            le::Put32(image.data() + directory, imgfs::kDirMagic);
            le::Put32(image.data() + directory + 8, imgfs::kMagicModule);
        }
        ri::AsusGalaxyImage result;
        std::string error;
        Check(ri::DecodeAsusGalaxyCap(Encode(image), result, error),
              "package with trailing partition decodes", failures);
        const auto storage = std::span<const uint8_t>(result.storage).first(result.imgfs_end);
        const auto translator = imgfs::Translator::Detect(storage, result.imgfs_offset);
        const imgfs::VolumeRead read = [&](uint32_t offset, uint32_t length) {
            return translator.Read(storage, offset, length);
        };
        const auto dirents = imgfs::EnumerateChain(read, 0x200, ri::kAsusGalaxySectorBytes);
        const auto modules = imgfs::CollectModules(dirents, read);
        Check(modules.size() == 1 && translator.Translate(uint32_t(modules.front().dirent_off)) == 0x1A08,
              "module scan excludes directory in trailing partition", failures);
        Check(translator.Translate(0x400) == SIZE_MAX,
              "logical IMGFS addresses stop at the partition end", failures);
    }
    Reject({}, "signature missing", failures);
    auto raw = Encode(Fixture(false));
    for (size_t length : {size_t(19), size_t(0x804), size_t(0x80804)}) {
        Reject(std::vector<uint8_t>(raw.begin(), raw.begin() + length), "truncated", failures);
    }
    raw.pop_back();
    Reject(raw, "truncated", failures);
    for (size_t offset : {size_t(0x100), size_t(0x1000), kOs + 0x100}) {
        raw = Encode(Fixture(false));
        raw[offset] ^= 1;
        Reject(raw, "checksum mismatch", failures);
    }
    auto image = Fixture(false);
    le::Put32(image.data() + kDisk + 0x1BE + 8, 0xFFFFFFFF);
    Reject(Encode(image), "partition table invalid", failures);
    image = Fixture(false);
    le::Put32(image.data() + kDisk + 0x1CE + 8, 3);
    Reject(Encode(image), "partition table invalid", failures);
    image = Fixture(false);
    image[kDisk + 0x1CE + 4] = 0;
    Reject(Encode(image), "partition missing", failures);
    image = Fixture(false);
    image[kDisk + 0x1CE + 4] = 0x23;
    Reject(Encode(image), "OS partition duplicated", failures);
    image = Fixture(false);
    image[kDisk + 0x1BE + 4] = 0x25;
    Reject(Encode(image), "IMGFS partition duplicated", failures);
    image = Fixture(false);
    image[kImgfs] ^= 1;
    Reject(Encode(image), "IMGFS superblock invalid", failures);
    for (size_t field : {size_t(0x30), size_t(0x34), size_t(0x38), size_t(0x3C)}) {
        image = Fixture(false);
        le::Put32(image.data() + kOs + field, 0xFFFFFFFF);
        Reject(Encode(image), "SRPX image invalid", failures);
    }
    image = Fixture(false);
    le::Put16(image.data() + kOs + 0x44, 0);
    Reject(Encode(image), "SRPX image invalid", failures);
    image = Fixture(false);
    le::Put16(image.data() + kOs + 0x44, 0x1001);
    Reject(Encode(image), "SRPX image invalid", failures);
    image = Fixture(false);
    le::Put32(image.data() + kOs + 0x34, 0x13F0);
    Reject(Encode(image), "SRPX image invalid", failures);
    image = Fixture(true);
    image[kOs + 0x4D] = 0x0F;
    Reject(Encode(image), "SRPX image invalid", failures);
    for (uint32_t block_size : {0u, 0x100u, 0x10001u}) {
        image = Fixture(false);
        le::Put32(image.data() + kImgfs + cerfcore::kImgfsSbOffFirstDirBlock, block_size);
        Reject(Encode(image), "IMGFS superblock invalid", failures);
    }
    image = Fixture(false);
    le::Put32(image.data() + kImgfs + cerfcore::kImgfsSbOffDirentSize, 0);
    Reject(Encode(image), "IMGFS superblock invalid", failures);
    if (failures == 0) std::puts("asus_galaxy_image_test: all passed");
    return failures == 0 ? 0 : 1;
}
