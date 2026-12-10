#include <cerfcore/core/ga_palette_database.h>

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/cerf_paths.h>
#include <cerfcore/core/config_json.h>
#include <cerfcore/core/rgb_colors_json.h>
#include <cerfcore/peripherals/cerf_virt/cerf_virt_addr_map.h>

#include <nlohmann/json.hpp>

namespace cerfcore {

REGISTER_SERVICE(GaPaletteDatabase);

namespace {

constexpr char kGuestAdditions[] = "guest_additions";
constexpr char kPalettes[]       = "palettes";
constexpr char kId[]             = "id";
constexpr char kName[]           = "name";
constexpr char kBpp[]            = "bpp";
constexpr char kValues[]         = "values";

}

void GaPaletteDatabase::OnReady() {
    const nlohmann::json root = CfgReadInstalledJsonFile(DbJsonPath());
    for (const auto& p : root.at(kGuestAdditions).at(kPalettes))
        palettes_.push_back(DbGaPalette{p.at(kId).get<std::string>(), p.at(kName).get<std::string>(),
                                        p.at(kBpp).get<uint32_t>(),
                                        RgbColorsFromJson(p.at(kValues), CerfVirt::kPaletteEntries).value()});
}

const DbGaPalette* GaPaletteDatabase::DefaultFor(uint32_t bpp) const {
    for (const auto& p : palettes_)
        if (p.bpp == bpp) return &p;
    return nullptr;
}

}
