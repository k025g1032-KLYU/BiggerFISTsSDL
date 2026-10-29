#include "Gameplay/Combat/EncounterConfig.h"

#include <cstdio>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

int main(int argc, char** argv) {
    if (argc != 2) {
        return 1;
    }
    const std::filesystem::path directory = argv[1];
    EncounterConfig day1;
    EncounterConfig day2;
    std::string error;
    if (!LoadEncounterConfig(directory / "day1-encounter.cfg", day1, error) ||
        !LoadEncounterConfig(directory / "day2-encounter.cfg", day2, error)) {
        std::printf("FAIL: %s\n", error.c_str());
        return 1;
    }
    if (day1.waves.size() != 3 || day2.waves.size() != 3 ||
        day1.waves[0].spawns[0].total != 4 ||
        day1.waves[2].maximumActiveByType[1] != 1 ||
        day2.waves[2].maximumActive != 6 ||
        day2.waves[2].spawns[2].type != BattleEnemyType::ChargeUnit ||
        day2.waves[2].spawns[2].initial != 2) {
        std::puts("FAIL: encounter data differs from the original wave catalog");
        return 1;
    }
    EncounterConfig edited = day1;
    edited.waves[0].initialSpawnInterval = 0.125f;
    edited.waves[0].spawns.push_back({BattleEnemyType::MissileUnit, 2, 1, 4});
    edited.waves.push_back(edited.waves[0]);
    edited.waves.back().id = "extra_wave";
    const std::filesystem::path temporary = directory.parent_path() / "build" /
        ("BiggerFISTsEncounter_" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()) + ".cfg");
    if (!SaveEncounterConfig(temporary, edited, error)) {
        std::printf("FAIL: save: %s\n", error.c_str());
        return 1;
    }
    EncounterConfig roundTrip;
    const bool reloaded = LoadEncounterConfig(temporary, roundTrip, error);
    edited.waves[0].initialSpawnInterval = 0.2f;
    const bool replaced = SaveEncounterConfig(temporary, edited, error);
    EncounterConfig replacement;
    const bool replacementLoaded = replaced &&
        LoadEncounterConfig(temporary, replacement, error);
    std::filesystem::remove(temporary);
    if (!reloaded || roundTrip.waves.size() != 4 ||
        roundTrip.waves[0].spawns.size() != 2 ||
        roundTrip.waves[0].spawns[1].lane != 4 ||
        roundTrip.waves[0].initialSpawnInterval != 0.125f ||
        !replacementLoaded || replacement.waves[0].initialSpawnInterval != 0.2f) {
        std::printf("FAIL: edited encounter round trip: %s\n", error.c_str());
        return 1;
    }
    {
        std::ofstream malformed(temporary);
        malformed << "wave invalid 1 1 0 0 0 0 1 0 1\n"
            << "spawn MissileUnit 1 1 5\nendwave\n";
    }
    const int unchangedWaveCount = static_cast<int>(roundTrip.waves.size());
    if (LoadEncounterConfig(temporary, roundTrip, error) ||
        error.find("line 2") == std::string::npos ||
        static_cast<int>(roundTrip.waves.size()) != unchangedWaveCount) {
        std::puts("FAIL: invalid file was accepted or changed the active config");
        std::filesystem::remove(temporary);
        return 1;
    }
    std::filesystem::remove(temporary);
    edited.waves[0].spawns[1].lane = 5;
    if (ValidateEncounterConfig(edited, error) || error.find("lane") == std::string::npos) {
        std::puts("FAIL: invalid lane was accepted");
        return 1;
    }
    edited.waves[0].spawns[1].lane = 4;
    edited.waves[0].spawns[0].initial = 0;
    edited.waves[0].spawns[1].initial = 0;
    edited.waves[0].periodicSpawnInterval = 0.0f;
    if (ValidateEncounterConfig(edited, error)) {
        std::puts("FAIL: impossible wave was accepted");
        return 1;
    }
    std::puts("PASS: Day1 and Day2 original wave plans load");
    return 0;
}
