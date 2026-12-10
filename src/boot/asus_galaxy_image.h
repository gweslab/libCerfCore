#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace cerfcore::cerf::rom_image_parse {

inline constexpr uint32_t kAsusGalaxySectorBytes = 512;

struct AsusGalaxyImage {
    std::vector<uint8_t> ipl;
    std::vector<uint8_t> storage;
    std::vector<uint8_t> xip;
    size_t imgfs_offset = 0;
    size_t imgfs_end = 0;
};

bool IsAsusGalaxyCap(std::span<const uint8_t> raw);
bool DecodeAsusGalaxyCap(std::span<const uint8_t> raw, AsusGalaxyImage& out,
                        std::string& error);
bool DecodeAsusGalaxyStorageXip(std::span<const uint8_t> disk, std::vector<uint8_t>& xip);

}
