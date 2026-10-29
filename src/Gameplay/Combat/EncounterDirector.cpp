#include "Gameplay/Combat/EncounterDirector.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {
constexpr float kTimeEpsilon = 0.00001f;
}

EncounterDirector::EncounterDirector(EncounterConfig config) : config_(std::move(config)) {
}

void EncounterDirector::SetConfig(EncounterConfig config) {
    config_ = std::move(config);
    Reset();
}

void EncounterDirector::Reset() {
    waveIndex_ = 0;
    spawned_.clear();
    initialSpawned_.clear();
    previousActive_.clear();
    respawnTimers_.clear();
    initialPlanIndex_ = 0;
    periodicPlanIndex_ = 0;
    spawnTimer_ = 0.0f;
    interWaveTimer_ = 0.0f;
    started_ = false;
    initialComplete_ = false;
    interWave_ = false;
    complete_ = false;
}

void EncounterDirector::Start() {
    Reset();
    started_ = true;
    if (config_.waves.empty()) {
        complete_ = true;
    } else {
        BeginWave(0);
    }
}

const BattleWave* EncounterDirector::GetCurrentWave() const {
    return waveIndex_ >= 0 && waveIndex_ < GetWaveCount()
        ? &config_.waves[waveIndex_] : nullptr;
}

int EncounterDirector::GetSpawnedCount(BattleEnemyType type) const {
    const BattleWave* wave = GetCurrentWave();
    if (!wave) return 0;
    int count = 0;
    for (std::size_t index = 0; index < wave->spawns.size(); ++index) {
        if (index < spawned_.size() && wave->spawns[index].type == type)
            count += spawned_[index];
    }
    return count;
}

void EncounterDirector::BeginWave(int index) {
    waveIndex_ = index;
    const std::size_t groups = config_.waves[index].spawns.size();
    spawned_.assign(groups, 0);
    initialSpawned_.assign(groups, 0);
    previousActive_.assign(groups, 0);
    respawnTimers_.assign(groups, {});
    initialPlanIndex_ = 0;
    periodicPlanIndex_ = 0;
    initialComplete_ = false;
    interWave_ = false;
    interWaveTimer_ = 0.0f;
    spawnTimer_ = config_.waves[index].firstSpawnDelay;
}

bool EncounterDirector::CanSpawn(std::size_t planIndex,
    const std::vector<int>& active) const {
    const BattleWave* wave = GetCurrentWave();
    if (wave == nullptr || planIndex >= wave->spawns.size()) {
        return false;
    }
    int total = 0;
    int typeCount = 0;
    const BattleEnemyType type = wave->spawns[planIndex].type;
    for (std::size_t index = 0; index < active.size(); ++index) {
        total += active[index];
        if (wave->spawns[index].type == type) typeCount += active[index];
    }
    const std::size_t index = BattleEnemyTypeIndex(type);
    return total < wave->maximumActive &&
        typeCount < wave->maximumActiveByType[index];
}

bool EncounterDirector::TrySpawn(std::size_t planIndex,
    std::vector<int>& active, const Spawn& spawn) {
    const BattleWave* wave = GetCurrentWave();
    if (!wave || !CanSpawn(planIndex, active) || !spawn ||
        !spawn(wave->spawns[planIndex], planIndex)) {
        return false;
    }
    ++spawned_[planIndex];
    ++active[planIndex];
    return true;
}

bool EncounterDirector::InitialComplete() const {
    const BattleWave* wave = GetCurrentWave();
    if (wave == nullptr) {
        return true;
    }
    for (std::size_t index = 0; index < wave->spawns.size(); ++index) {
        if (initialSpawned_[index] < wave->spawns[index].initial) {
            return false;
        }
    }
    return true;
}

bool EncounterDirector::AllSpawned() const {
    const BattleWave* wave = GetCurrentWave();
    if (wave == nullptr) {
        return true;
    }
    for (std::size_t index = 0; index < wave->spawns.size(); ++index) {
        if (spawned_[index] < wave->spawns[index].total) {
            return false;
        }
    }
    return true;
}

void EncounterDirector::Update(float seconds, std::vector<int> active,
    std::size_t projectileCount, const Spawn& spawn) {
    if (!started_ || complete_ || !std::isfinite(seconds) || seconds < 0.0f ||
        std::any_of(active.begin(), active.end(), [](int count) { return count < 0; })) {
        return;
    }
    if (interWave_) {
        interWaveTimer_ = std::max(0.0f, interWaveTimer_ - seconds);
        if (interWaveTimer_ <= kTimeEpsilon) {
            BeginWave(waveIndex_ + 1);
        }
        return;
    }
    const BattleWave* wave = GetCurrentWave();
    if (wave == nullptr) {
        complete_ = true;
        return;
    }
    if (active.size() != wave->spawns.size()) return;
    for (std::size_t index = 0; index < wave->spawns.size(); ++index) {
        const EnemySpawnPlan& plan = wave->spawns[index];
        auto& timers = respawnTimers_[index];
        const int defeated = std::max(0, previousActive_[index] - active[index]);
        const int available = std::max(0, plan.total - spawned_[index] -
            static_cast<int>(timers.size()));
        for (int count = 0; count < std::min(defeated, available); ++count) {
            timers.push_back(wave->defeatRespawnDelay);
        }
    }
    for (auto& timers : respawnTimers_) {
        for (float& timer : timers) {
            timer = std::max(0.0f, timer - seconds);
        }
    }

    bool completedInitialThisStep = false;
    if (!initialComplete_) {
        spawnTimer_ = std::max(0.0f, spawnTimer_ - seconds);
        if (spawnTimer_ <= kTimeEpsilon) {
            bool spawned = false;
            for (std::size_t offset = 0; offset < wave->spawns.size(); ++offset) {
                const std::size_t planIndex =
                    (initialPlanIndex_ + offset) % wave->spawns.size();
                const EnemySpawnPlan& plan = wave->spawns[planIndex];
                if (initialSpawned_[planIndex] >= plan.initial ||
                    spawned_[planIndex] >= plan.total || !TrySpawn(planIndex, active, spawn)) {
                    continue;
                }
                ++initialSpawned_[planIndex];
                initialPlanIndex_ = (planIndex + 1) % wave->spawns.size();
                spawned = true;
                break;
            }
            if (InitialComplete()) {
                initialComplete_ = true;
                completedInitialThisStep = true;
                spawnTimer_ = wave->periodicSpawnInterval;
            } else if (spawned) {
                spawnTimer_ = wave->initialSpawnInterval;
            }
        }
    }

    if (initialComplete_) {
        for (std::size_t index = 0; index < wave->spawns.size(); ++index) {
            const EnemySpawnPlan& plan = wave->spawns[index];
            auto& timers = respawnTimers_[index];
            for (auto timer = timers.begin(); timer != timers.end();) {
                if (*timer > kTimeEpsilon || !CanSpawn(index, active)) {
                    ++timer;
                } else if (spawned_[index] >= plan.total ||
                    TrySpawn(index, active, spawn)) {
                    timer = timers.erase(timer);
                } else {
                    ++timer;
                }
            }
        }
        if (wave->periodicSpawnInterval > kTimeEpsilon &&
            !completedInitialThisStep) {
            spawnTimer_ = std::max(0.0f, spawnTimer_ - seconds);
            if (spawnTimer_ <= kTimeEpsilon) {
                for (std::size_t offset = 0; offset < wave->spawns.size(); ++offset) {
                    const std::size_t planIndex =
                        (periodicPlanIndex_ + offset) % wave->spawns.size();
                    const EnemySpawnPlan& plan = wave->spawns[planIndex];
                    if (spawned_[planIndex] +
                            static_cast<int>(respawnTimers_[planIndex].size()) >=
                            plan.total || !TrySpawn(planIndex, active, spawn)) {
                        continue;
                    }
                    periodicPlanIndex_ = (planIndex + 1) % wave->spawns.size();
                    break;
                }
                spawnTimer_ = wave->periodicSpawnInterval;
            }
        }
    }
    previousActive_ = active;
    if (!AllSpawned() ||
        std::any_of(active.begin(), active.end(), [](int count) { return count > 0; }) ||
        (wave->waitForProjectiles && projectileCount > 0)) {
        return;
    }
    if (waveIndex_ + 1 >= GetWaveCount()) {
        complete_ = true;
    } else {
        interWave_ = true;
        interWaveTimer_ = wave->interWaveDelay;
    }
}
