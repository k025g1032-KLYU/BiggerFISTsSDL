#pragma once

#include "Gameplay/Combat/EncounterConfig.h"

#include <array>
#include <cstddef>
#include <functional>
#include <vector>

class EncounterDirector {
public:
    using Spawn = std::function<bool(const EnemySpawnPlan&, std::size_t)>;

    explicit EncounterDirector(EncounterConfig config = {});
    void SetConfig(EncounterConfig config);
    void Start();
    void Reset();
    void Update(float seconds, std::vector<int> activeByGroup,
        std::size_t projectileCount, const Spawn& spawn);

    bool IsComplete() const { return complete_; }
    bool IsInterWave() const { return interWave_; }
    int GetWaveIndex() const { return waveIndex_; }
    int GetWaveCount() const { return static_cast<int>(config_.waves.size()); }
    int GetSpawnedCount(BattleEnemyType type) const;
    const BattleWave* GetCurrentWave() const;

private:
    bool CanSpawn(std::size_t planIndex, const std::vector<int>& active) const;
    bool TrySpawn(std::size_t planIndex, std::vector<int>& active,
        const Spawn& spawn);
    bool InitialComplete() const;
    bool AllSpawned() const;
    void BeginWave(int index);

    EncounterConfig config_;
    int waveIndex_ = 0;
    std::vector<int> spawned_;
    std::vector<int> initialSpawned_;
    std::vector<int> previousActive_;
    std::vector<std::vector<float>> respawnTimers_;
    std::size_t initialPlanIndex_ = 0;
    std::size_t periodicPlanIndex_ = 0;
    float spawnTimer_ = 0.0f;
    float interWaveTimer_ = 0.0f;
    bool started_ = false;
    bool initialComplete_ = false;
    bool interWave_ = false;
    bool complete_ = false;
};
