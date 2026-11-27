#pragma once

#include "Data/SceneConfig.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace CombatAltitude {
inline constexpr float kDefaultOffset = 1.7f;
inline constexpr float kGeneratorRelativeY = 2.95f;
inline constexpr float kMaximumOffset = 1000.0f;

inline std::string PathText(const std::filesystem::path& path) {
    const auto bytes = path.u8string();
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

inline bool Load(const std::filesystem::path& path, float& offset,
    std::string& error) {
    std::ifstream input(path);
    if (!input) {
        error = "Could not open '" + PathText(path) + "'";
        return false;
    }
    bool found = false;
    float parsedOffset = offset;
    std::string line;
    int lineNumber = 0;
    while (std::getline(input, line)) {
        ++lineNumber;
        std::istringstream tokens(line);
        std::string key;
        if (!(tokens >> key) || key.starts_with('#')) continue;
        float value = 0.0f;
        std::string extra;
        if (key != "combatAltitudeOffset" || found || !(tokens >> value) ||
            (tokens >> extra) || !std::isfinite(value) || value < 0.0f ||
            value > kMaximumOffset) {
            error = "Invalid combat altitude in '" + PathText(path) +
                "' line " + std::to_string(lineNumber);
            return false;
        }
        parsedOffset = value;
        found = true;
    }
    if (input.bad() || !found) {
        error = "Missing or unreadable combatAltitudeOffset in '" +
            PathText(path) + "'";
        return false;
    }
    offset = parsedOffset;
    return true;
}

inline bool IsAirborneSceneModel(const std::string& id) {
    return id == "defense_generator" || id == "left_fist" ||
        id == "right_fist" || id == "left_upper_arm" ||
        id == "right_upper_arm" || id == "target" ||
        id.starts_with("target_");
}

inline void ResolveScene(SceneConfig& scene, float offset) {
    scene.cameraPosition.y += offset;
    for (SceneModelConfig& model : scene.models) {
        if (IsAirborneSceneModel(model.id)) model.position.y += offset;
    }
}
}
