#include <cerfcore/core/ga_color_scheme_database.h>

#include <cerfcore/core/cerf_emulator.h>
#include <cerfcore/core/cerf_paths.h>
#include <cerfcore/core/config_json.h>
#include <cerfcore/core/rgb_colors_json.h>
#include <cerfcore/peripherals/cerf_virt/cerf_virt_addr_map.h>

#include <nlohmann/json.hpp>

namespace cerfcore {

REGISTER_SERVICE(GaColorSchemeDatabase);

namespace {

constexpr char kGuestAdditions[] = "guest_additions";
constexpr char kColorSchemes[]   = "color_schemes";
constexpr char kId[]             = "id";
constexpr char kName[]           = "name";
constexpr char kValues[]         = "values";

}

void GaColorSchemeDatabase::OnReady() {
    const nlohmann::json root = CfgReadInstalledJsonFile(DbJsonPath());
    for (const auto& s : root.at(kGuestAdditions).at(kColorSchemes))
        schemes_.push_back(DbGaColorScheme{s.at(kId).get<std::string>(), s.at(kName).get<std::string>(),
                                           RgbColorsFromJson(s.at(kValues), CerfVirt::kColorSchemeMax).value()});
}

}
