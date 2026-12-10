#pragma once

#include <cerfcore/core/device_config.h>
#include <cerfcore/core/service.h>

#include <nlohmann/json.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace cerfcore {

class ConfigMutableFields : public Service {
public:
    using Service::Service;

    void LoadBoardConfig(const nlohmann::json& board, bool live,
                         std::map<std::string, BoardConfigEntry, std::less<>>& out, const std::string& path);
    void LoadBoardFields(const nlohmann::json& board, LiveDeviceSettings& live, const std::string& path);
    void LoadScreenFields(const nlohmann::json& board, LiveDeviceSettings& live, const std::string& path);
    void LoadShareFolder(const nlohmann::json& ga, LiveDeviceSettings& live, const std::string& path);
    void LoadShareFolderMountPoint(const nlohmann::json& ga, LiveDeviceSettings& live, const std::string& path);
    void LoadColorScheme(const nlohmann::json& ga, LiveDeviceSettings& live, const std::string& path);
    void LoadGaFontSize(const nlohmann::json& ga, LiveDeviceSettings& live, const std::string& path);
    void LoadGaClearType(const nlohmann::json& ga, LiveDeviceSettings& live, const std::string& path);
    void LoadGaAllowUntrustedApps(const nlohmann::json& ga, LiveDeviceSettings& live, const std::string& path);
    void LoadGaDeveloperUnlock(const nlohmann::json& ga, LiveDeviceSettings& live, const std::string& path);
    void LoadGaPalette(const nlohmann::json& ga, LiveDeviceSettings& live, const std::string& path);
    void LoadGaFields(const nlohmann::json& ga, LiveDeviceSettings& live, const std::string& path);
    void LoadHud(const nlohmann::json& root, LiveDeviceSettings& live, const std::string& path);
    void LoadShaders(const nlohmann::json& root, LiveDeviceSettings& live, const std::string& path);
    void LoadAll(const nlohmann::json& root, LiveDeviceSettings& live, const std::string& path);

private:
    std::optional<std::vector<uint32_t>> ReadGaRgbColors(const nlohmann::json& ga, const char* key, size_t max_colors,
                                                         const std::string& path);
};

}
