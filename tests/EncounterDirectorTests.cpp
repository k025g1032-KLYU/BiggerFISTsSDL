#include "Gameplay/Combat/EncounterDirector.h"

#include <array>
#include <cstdio>
#include <filesystem>
#include <string>

int main(int argc, char** argv) {
    if (argc != 2) {
        return 1;
    }
    EncounterConfig config;
    std::string error;
    if (!LoadEncounterConfig(std::filesystem::path(argv[1]) / "day1-encounter.cfg",
            config, error)) {
        std::printf("FAIL: %s\n", error.c_str());
        return 1;
    }
    EncounterDirector director(config);
    director.Start();
    std::vector<int> active(config.waves[0].spawns.size(), 0);
    int spawned = 0;
    auto spawn = [&](const EnemySpawnPlan& plan, std::size_t) {
        ++spawned;
        return plan.lane >= 0;
    };
    for (int step = 0; step < 14; ++step) {
        director.Update(1.0f / 60.0f, active, 0, spawn);
    }
    if (spawned != 0) {
        std::puts("FAIL: first spawn occurred before 0.25 seconds");
        return 1;
    }
    director.Update(1.0f / 60.0f, active, 0, spawn);
    if (spawned != 1 || director.GetWaveIndex() != 0) {
        std::puts("FAIL: first enemy did not spawn at 0.25 seconds");
        return 1;
    }
    active[0] = 1;
    director.Update(1.0f / 60.0f, active, 0, spawn);
    active[0] = 0;
    for (int step = 0; step < 180; ++step) {
        director.Update(1.0f / 60.0f, active, 0, spawn);
    }
    if (spawned != 2 || director.GetSpawnedCount(BattleEnemyType::MissileUnit) != 2) {
        std::puts("FAIL: defeated enemy did not respawn after 3 seconds");
        return 1;
    }
    active[0] = 2;
    for (int step = 0; step < 600; ++step) {
        director.Update(1.0f / 60.0f, active, 0, spawn);
    }
    if (spawned != 2) {
        std::puts("FAIL: periodic spawn exceeded active capacity");
        return 1;
    }
    active[0] = 1;
    for (int step = 0; step < 180; ++step) {
        director.Update(1.0f / 60.0f, active, 0, spawn);
    }
    if (spawned != 3) {
        std::puts("FAIL: replacement did not spawn after capacity opened");
        return 1;
    }
    active[0] = 2;
    for (int step = 0; step < 600; ++step) {
        director.Update(1.0f / 60.0f, active, 0, spawn);
    }
    if (spawned != 3) {
        std::puts("FAIL: active capacity exceeded");
        return 1;
    }
    director.Reset();
    if (director.IsComplete() || director.GetSpawnedCount(BattleEnemyType::MissileUnit) != 0) {
        std::puts("FAIL: reset retained battle progress");
        return 1;
    }
    EncounterConfig split;
    BattleWave wave = config.waves[0];
    wave.maximumActive = 2;
    wave.maximumActiveByType = {2, 0, 0};
    wave.initialSpawnInterval = 0.1f;
    wave.periodicSpawnInterval = 0.0f;
    wave.defeatRespawnDelay = 0.5f;
    wave.spawns = {{BattleEnemyType::MissileUnit, 2, 1, 0},
        {BattleEnemyType::MissileUnit, 2, 1, 4}};
    split.waves.push_back(wave);
    EncounterDirector splitDirector(split);
    splitDirector.Start();
    std::vector<int> splitActive(2, 0);
    std::vector<std::size_t> groups;
    auto splitSpawn = [&](const EnemySpawnPlan& plan, std::size_t group) {
        if (plan.lane != (group == 0 ? 0 : 4)) return false;
        groups.push_back(group);
        return true;
    };
    for (int step = 0; step < 15; ++step)
        splitDirector.Update(1.0f / 60.0f, splitActive, 0, splitSpawn);
    splitActive[0] = 1;
    for (int step = 0; step < 6; ++step)
        splitDirector.Update(1.0f / 60.0f, splitActive, 0, splitSpawn);
    if (groups != std::vector<std::size_t>{0, 1}) {
        std::puts("FAIL: initial groups did not spawn in their own lanes");
        return 1;
    }
    splitActive = {0, 1};
    for (int step = 0; step < 31; ++step)
        splitDirector.Update(1.0f / 60.0f, splitActive, 0, splitSpawn);
    if (groups != std::vector<std::size_t>{0, 1, 0} ||
        splitDirector.GetSpawnedCount(BattleEnemyType::MissileUnit) != 3) {
        std::puts("FAIL: defeated enemy was not replaced from its own group");
        return 1;
    }
    std::puts("PASS: delayed spawn, periodic spawn, capacity and reset");
    return 0;
}
