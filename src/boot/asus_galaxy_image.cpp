#include "asus_galaxy_image.h"

#include "ce_imgfs_xpress.h"
#include "rom_image_parse.h"
#include "rom_record_layout.h"
#include <cerfcore/core/byte_order.h>

#include <array>
#include <cstring>
#include <string_view>
#include <utility>

namespace cerfcore::cerf::rom_image_parse {

namespace {

constexpr std::array<uint8_t, 4> kXorKey = {0xDF, 0xC0, 0x7B, 0xA8};
constexpr std::string_view kIplSignature = "iplGalaxyG4";
constexpr size_t kLanguageBytes = 4;
constexpr size_t kIplBytes = 0x800;
constexpr size_t kBootBytes = 0x80000;
constexpr size_t kSectorBytes = kAsusGalaxySectorBytes;
constexpr size_t kPartitionTableOffset = 0x1BE;
constexpr size_t kPartitionRecordBytes = 16;
constexpr uint32_t kSrpxSignature = 0x58505253;
constexpr size_t kSrpxTableOffset = 0x44;
constexpr uint32_t kSrpxBlockBytes = 0x1000;
constexpr uint32_t kMaxXipBytes = 0x10000000;

struct Partition {
    uint8_t type = 0;
    size_t offset = 0;
    size_t size = 0;
};

bool ChecksumMatches(std::span<const uint8_t> bytes) {
    if (bytes.size() < 4) return false;
    uint32_t low = 0;
    uint32_t high = 0;
    for (size_t i = 0; i < bytes.size(); ++i) {
        const uint8_t value = i < bytes.size() - 4 ? bytes[i] : 0;
        low = (low + value) % 65521u;
        high = (high + low) % 65521u;
    }
    return ((high << 16) | low) == le::U32(bytes.data(), bytes.size() - 4);
}

bool ReadPartitions(std::span<const uint8_t> disk,
                    std::array<Partition, 4>& partitions) {
    if (disk.size() < 2 * kSectorBytes || le::U16(disk.data(), 0x1FE) != 0xAA55)
        return false;
    if (std::memcmp(disk.data() + kSectorBytes, "MSFLSH50", 8) != 0)
        return false;
    for (size_t i = 0; i < partitions.size(); ++i) {
        const uint8_t* record = disk.data() + kPartitionTableOffset
                             + i * kPartitionRecordBytes;
        const uint8_t type = record[4];
        if (type == 0) continue;
        const uint64_t offset = uint64_t(le::U32(record, 8)) * kSectorBytes;
        const uint64_t size = uint64_t(le::U32(record, 12)) * kSectorBytes;
        if (offset < 2 * kSectorBytes || size == 0 || offset > disk.size()
            || size > disk.size() - offset) return false;
        for (size_t j = 0; j < i; ++j) {
            const auto& previous = partitions[j];
            if (previous.size != 0 && offset < previous.offset + previous.size
                && previous.offset < offset + size) return false;
        }
        partitions[i] = {type, size_t(offset), size_t(size)};
    }
    return true;
}

bool ExpandSrpx(std::span<const uint8_t> bytes, std::vector<uint8_t>& out) {
    if (bytes.size() < kSrpxTableOffset || le::U32(bytes.data(), 0x30) != 5
        || le::U32(bytes.data(), 0x40) != kSrpxSignature
        || le::U32(bytes.data(), 0x3C) != kSrpxBlockBytes) return false;
    const uint32_t header_size = le::U32(bytes.data(), 0x34);
    const uint32_t count = le::U32(bytes.data(), 0x38);
    if (count == 0 || count > kMaxXipBytes / kSrpxBlockBytes
        || uint64_t(kSrpxTableOffset) + uint64_t(count) * 2 > header_size
        || header_size > bytes.size()) return false;
    size_t cursor = header_size;
    for (uint32_t i = 0; i < count; ++i) {
        const uint16_t size = le::U16(bytes.data(), kSrpxTableOffset + size_t(i) * 2);
        if (size == 0 || size > kSrpxBlockBytes || size > bytes.size() - cursor)
            return false;
        cursor += size;
    }
    out.reserve(size_t(count) * kSrpxBlockBytes);
    cursor = header_size;
    for (uint32_t i = 0; i < count; ++i) {
        const uint16_t size = le::U16(bytes.data(), kSrpxTableOffset + size_t(i) * 2);
        const auto block = bytes.subspan(cursor, size);
        if (size == kSrpxBlockBytes) {
            out.insert(out.end(), block.begin(), block.end());
        } else {
            const auto decoded = ce_imgfs_xpress::Decompress(block.data(), block.size(),
                                                            kSrpxBlockBytes);
            if (decoded.size() != kSrpxBlockBytes) return false;
            out.insert(out.end(), decoded.begin(), decoded.end());
        }
        cursor += size;
    }
    return le::U32(out.data(), kRomSignatureOffset) == kRomSignature;
}

}

bool DecodeAsusGalaxyStorageXip(std::span<const uint8_t> disk, std::vector<uint8_t>& xip) {
    std::array<Partition, 4> partitions{};
    if (!ReadPartitions(disk, partitions)) return false;

    const Partition* os = nullptr;
    for (const auto& partition : partitions) {
        if (partition.type != 0x23) continue;
        if (os) return false;
        os = &partition;
    }
    if (!os) return false;
    std::vector<uint8_t> decoded;
    if (!ExpandSrpx(disk.subspan(os->offset, os->size), decoded)) return false;
    xip = std::move(decoded);
    return true;
}

bool IsAsusGalaxyCap(std::span<const uint8_t> raw) {
    constexpr size_t signature_offset = kLanguageBytes + 4;
    if (raw.size() < signature_offset + kIplSignature.size()) return false;
    for (size_t i = 0; i < kIplSignature.size(); ++i) {
        const size_t at = signature_offset + i;
        if ((raw[at] ^ kXorKey[at % kXorKey.size()]) != uint8_t(kIplSignature[i]))
            return false;
    }
    return true;
}

bool DecodeAsusGalaxyCap(std::span<const uint8_t> raw, AsusGalaxyImage& out,
                        std::string& error) {
    error.clear();
    if (!IsAsusGalaxyCap(raw)) {
        error = "ASUS Galaxy G4 signature missing";
        return false;
    }
    constexpr size_t disk_offset = kIplBytes + kBootBytes;
    if (raw.size() % 4 != 0 || raw.size() < kLanguageBytes + disk_offset + kSectorBytes * 2) {
        error = "ASUS Galaxy package truncated";
        return false;
    }
    std::vector<uint8_t> decoded(raw.size() - kLanguageBytes);
    for (size_t i = 0; i < decoded.size(); ++i) {
        const size_t source = i + kLanguageBytes;
        decoded[i] = raw[source] ^ kXorKey[source % kXorKey.size()];
    }
    const std::span<const uint8_t> bytes(decoded);
    if (!ChecksumMatches(bytes.first(kIplBytes))
        || !ChecksumMatches(bytes.subspan(kIplBytes, kBootBytes))
        || !ChecksumMatches(bytes.subspan(disk_offset))) {
        error = "ASUS Galaxy checksum mismatch";
        return false;
    }
    const auto disk = bytes.subspan(disk_offset);
    std::array<Partition, 4> partitions{};
    if (!ReadPartitions(disk, partitions)) {
        error = "ASUS Galaxy partition table invalid";
        return false;
    }
    const Partition* os = nullptr;
    const Partition* imgfs = nullptr;
    for (const auto& partition : partitions) {
        if (partition.type == 0x23) {
            if (os) {
                error = "ASUS Galaxy OS partition duplicated";
                return false;
            }
            os = &partition;
        } else if (partition.type == 0x25) {
            if (imgfs) {
                error = "ASUS Galaxy IMGFS partition duplicated";
                return false;
            }
            imgfs = &partition;
        }
    }
    if (!os || !imgfs) {
        error = "ASUS Galaxy OS or IMGFS partition missing";
        return false;
    }
    ImgfsSuperblock superblock;
    if (!ReadImgfsSuperblock(disk.subspan(imgfs->offset, imgfs->size), 0, superblock)
        || superblock.dirent_size != kImgfsDirentSize
        || superblock.first_dir_block < kSectorBytes || superblock.first_dir_block >= imgfs->size
        || superblock.dir_block_sectors == 0
        || superblock.dir_block_sectors > (imgfs->size - superblock.first_dir_block) / kSectorBytes) {
        error = "ASUS Galaxy IMGFS superblock invalid";
        return false;
    }
    AsusGalaxyImage image;
    if (!ExpandSrpx(disk.subspan(os->offset, os->size), image.xip)) {
        error = "ASUS Galaxy SRPX image invalid";
        return false;
    }
    const auto ipl = bytes.first(kIplBytes);
    image.ipl.assign(ipl.begin(), ipl.end());
    le::Put32(image.ipl.data() + image.ipl.size() - 4, 0);
    image.storage.assign(disk.begin(), disk.end());
    le::Put32(image.storage.data() + image.storage.size() - 4, 0);
    image.imgfs_offset = imgfs->offset;
    image.imgfs_end = imgfs->offset + imgfs->size;
    out = std::move(image);
    return true;
}

}
