#include "Gameplay/Combat/EncounterConfig.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <utility>
#ifdef _WIN32
#include <Windows.h>
#endif

namespace {
std::string ToUtf8(const std::filesystem::path& path) {
    const auto value = path.u8string();
    return {reinterpret_cast<const char*>(value.data()), value.size()};
}

const char* EnemyTypeName(BattleEnemyType type) {
    switch (type) {
    case BattleEnemyType::MissileUnit: return "MissileUnit";
    case BattleEnemyType::Bomber: return "Bomber";
    case BattleEnemyType::ChargeUnit: return "ChargeUnit";
    }
    return "Unknown";
}

bool ParseEnemyType(const std::string& name, BattleEnemyType& type) {
    if (name == "MissileUnit") type = BattleEnemyType::MissileUnit;
    else if (name == "Bomber") type = BattleEnemyType::Bomber;
    else if (name == "ChargeUnit") type = BattleEnemyType::ChargeUnit;
    else return false;
    return true;
}

bool ValidTime(float value) {
    return std::isfinite(value) && value >= 0.0f;
}

bool ValidateWave(const BattleWave& wave, std::string& error) {
    if (wave.id.empty() || wave.id.find_first_of(" \t\r\n#") != std::string::npos) {
        error = "Wave ID must be a nonempty single token";
        return false;
    }
    if (wave.maximumActive <= 0) {
        error = "Maximum active enemies must be positive";
        return false;
    }
    if (!ValidTime(wave.firstSpawnDelay) || !ValidTime(wave.initialSpawnInterval) ||
        !ValidTime(wave.periodicSpawnInterval) || !ValidTime(wave.defeatRespawnDelay) ||
        !ValidTime(wave.interWaveDelay)) {
        error = "Spawn delays must be finite and nonnegative";
        return false;
    }
    if (wave.spawns.empty()) {
        error = "Wave must contain at least one spawn group";
        return false;
    }
    std::int64_t initialCount = 0;
    for (int cap : wave.maximumActiveByType) {
        if (cap < 0 || cap > wave.maximumActive) {
            error = "Enemy type capacity must be between 0 and the wave capacity";
            return false;
        }
    }
    for (const EnemySpawnPlan& plan : wave.spawns) {
        const std::size_t type = BattleEnemyTypeIndex(plan.type);
        if (type >= wave.maximumActiveByType.size()) {
            error = "Unknown enemy type";
            return false;
        }
        if (plan.total <= 0 || plan.initial < 0 || plan.initial > plan.total ||
            plan.lane < 0 || plan.lane > 4 || wave.maximumActiveByType[type] == 0) {
            error = "Spawn group needs a valid count, lane 0..4 and positive type capacity";
            return false;
        }
        initialCount += plan.initial;
    }
    if (initialCount == 0 && wave.periodicSpawnInterval == 0.0f) {
        error = "Wave cannot start: add an initial enemy or a periodic interval";
        return false;
    }
    return true;
}

std::string Location(const std::filesystem::path& path, int line) {
    return "'" + ToUtf8(path) + "' line " + std::to_string(line) + ": ";
}
}

bool ValidateEncounterConfig(const EncounterConfig& config, std::string& error) {
    error.clear();
    if (config.waves.empty()) {
        error = "Encounter must contain at least one wave";
        return false;
    }
    for (std::size_t index = 0; index < config.waves.size(); ++index) {
        if (!ValidateWave(config.waves[index], error)) {
            error = "Wave " + std::to_string(index + 1) + ": " + error;
            return false;
        }
        for (std::size_t previous = 0; previous < index; ++previous) {
            if (config.waves[previous].id == config.waves[index].id) {
                error = "Wave " + std::to_string(index + 1) + ": duplicate ID '" +
                    config.waves[index].id + "'";
                return false;
            }
        }
    }
    return true;
}

bool LoadEncounterConfig(const std::filesystem::path& path,
    EncounterConfig& config, std::string& error) {
    error.clear();
    std::ifstream input(path);
    if (!input) {
        error = "Could not open encounter config '" + ToUtf8(path) + "'";
        return false;
    }
    EncounterConfig parsed;
    BattleWave current;
    bool insideWave = false;
    bool sawInitialInterval = false;
    std::string line;
    int lineNumber = 0;
    while (std::getline(input, line)) {
        ++lineNumber;
        std::istringstream fields(line);
        std::string command;
        if (!(fields >> command) || command.starts_with('#')) continue;
        std::string extra;
        if (command == "wave" && !insideWave) {
            int wait = -1;
            current = {};
            if (!(fields >> current.id >> current.maximumActive >>
                    current.maximumActiveByType[0] >> current.maximumActiveByType[1] >>
                    current.maximumActiveByType[2] >> current.firstSpawnDelay >>
                    current.periodicSpawnInterval >> current.defeatRespawnDelay >>
                    current.interWaveDelay >> wait) || (fields >> extra) ||
                (wait != 0 && wait != 1) || current.maximumActive <= 0 ||
                !ValidTime(current.firstSpawnDelay) ||
                !ValidTime(current.periodicSpawnInterval) ||
                !ValidTime(current.defeatRespawnDelay) ||
                !ValidTime(current.interWaveDelay) ||
                std::any_of(current.maximumActiveByType.begin(),
                    current.maximumActiveByType.end(), [&](int cap) {
                        return cap < 0 || cap > current.maximumActive;
                    })) {
                error = Location(path, lineNumber) + "Invalid wave header";
                return false;
            }
            if (std::any_of(parsed.waves.begin(), parsed.waves.end(),
                    [&](const BattleWave& wave) { return wave.id == current.id; })) {
                error = Location(path, lineNumber) + "Duplicate wave ID '" +
                    current.id + "'";
                return false;
            }
            current.waitForProjectiles = wait != 0;
            insideWave = true;
            sawInitialInterval = false;
        } else if (command == "initialInterval" && insideWave && !sawInitialInterval) {
            if (!(fields >> current.initialSpawnInterval) || (fields >> extra) ||
                !ValidTime(current.initialSpawnInterval)) {
                error = Location(path, lineNumber) + "Invalid initial spawn interval";
                return false;
            }
            sawInitialInterval = true;
        } else if (command == "spawn" && insideWave) {
            std::string type;
            EnemySpawnPlan plan;
            if (!(fields >> type >> plan.total >> plan.initial >> plan.lane) ||
                (fields >> extra) || !ParseEnemyType(type, plan.type) ||
                plan.total <= 0 || plan.initial < 0 || plan.initial > plan.total ||
                plan.lane < 0 || plan.lane > 4 ||
                current.maximumActiveByType[BattleEnemyTypeIndex(plan.type)] <= 0) {
                error = Location(path, lineNumber) + "Invalid spawn group or enemy type";
                return false;
            }
            current.spawns.push_back(plan);
        } else if (command == "endwave" && insideWave && !(fields >> extra)) {
            if (!ValidateWave(current, error)) {
                error = Location(path, lineNumber) + error;
                return false;
            }
            parsed.waves.push_back(std::move(current));
            current = {};
            insideWave = false;
        } else {
            error = Location(path, lineNumber) + "Unexpected command '" + command + "'";
            return false;
        }
    }
    if (input.bad()) {
        error = "Could not read encounter config '" + ToUtf8(path) + "'";
        return false;
    }
    if (insideWave) {
        error = Location(path, lineNumber + 1) + "Missing endwave";
        return false;
    }
    if (!ValidateEncounterConfig(parsed, error)) {
        error = "Invalid encounter config '" + ToUtf8(path) + "': " + error;
        return false;
    }
    config = std::move(parsed);
    return true;
}

bool SaveEncounterConfig(const std::filesystem::path& path,
    const EncounterConfig& config, std::string& error) {
    if (!ValidateEncounterConfig(config, error)) return false;
    const std::filesystem::path temporary = path.wstring() + L".tmp";
    {
        std::ofstream output(temporary, std::ios::trunc);
        if (!output) {
            error = "Could not write '" + ToUtf8(temporary) + "'";
            return false;
        }
        output << "# wave id maxTotal maxMissile maxBomber maxCharge first periodic respawn interWave waitProjectiles\n";
        output << std::setprecision(9);
        for (const BattleWave& wave : config.waves) {
            output << "wave " << wave.id << ' ' << wave.maximumActive;
            for (int cap : wave.maximumActiveByType) output << ' ' << cap;
            output << ' ' << wave.firstSpawnDelay << ' ' << wave.periodicSpawnInterval
                << ' ' << wave.defeatRespawnDelay << ' ' << wave.interWaveDelay
                << ' ' << static_cast<int>(wave.waitForProjectiles) << '\n';
            output << "initialInterval " << wave.initialSpawnInterval << '\n';
            for (const EnemySpawnPlan& plan : wave.spawns) {
                output << "spawn " << EnemyTypeName(plan.type) << ' ' << plan.total
                    << ' ' << plan.initial << ' ' << plan.lane << '\n';
            }
            output << "endwave\n";
        }
        output.close();
        if (!output) {
            error = "Could not finish writing '" + ToUtf8(temporary) + "'";
            return false;
        }
    }
#ifdef _WIN32
    if (!MoveFileExW(temporary.c_str(), path.c_str(),
            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        error = "Could not replace encounter config '" + ToUtf8(path) +
            "' (Windows error " + std::to_string(GetLastError()) + ")";
        std::filesystem::remove(temporary);
        return false;
    }
#else
    std::error_code code;
    std::filesystem::rename(temporary, path, code);
    if (code) {
        error = "Could not replace encounter config '" + ToUtf8(path) + "': " + code.message();
        std::filesystem::remove(temporary);
        return false;
    }
#endif
    error.clear();
    return true;
}
