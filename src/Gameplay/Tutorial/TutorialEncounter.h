#pragma once

#include "Data/BattleCombatConfig.h"
#include "Game/FirstPersonGame.h"
#include "Gameplay/Tutorial/TutorialSession.h"

#include <optional>

struct TutorialProjectileImpact {
    Vector3 position{};
    float scale = 1.0f;
    bool shieldAbsorbed = false;
};

struct TutorialDefenseShot {
    Vector3 spawn{};
    Vector3 target{};
    bool directApproach = false;
};

class TutorialEncounter {
public:
    explicit TutorialEncounter(BattleCombatConfig config = {}) : config_(config) {}

    void Start(FirstPersonGame& player);
    void EnterStep(TutorialStep step, FirstPersonGame& player);
    void ResetTargets(FirstPersonGame& player);
    void UpdateBeforePlayer(float seconds, const TutorialSession& tutorial,
        FirstPersonGame& player);
    bool ResolveAfterPlayer(FirstPersonGame& player);
    std::optional<TutorialProjectileImpact> ConsumeProjectileImpact();

    bool HasTrainingMissile() const { return missileActive_; }
    std::optional<Vector3> GetTrainingMissileDirection() const {
        return missileActive_ ? std::optional{missileDirection_} : std::nullopt;
    }
    const std::optional<TutorialDefenseShot>& GetDefenseShot() const {
        return defenseShot_;
    }
    int GetGeneratorMaximumHitPoints() const {
        return config_.enemy.generatorHitPoints;
    }
    int GetBaseMaximumHitPoints() const {
        return config_.enemy.baseHitPoints;
    }
    static constexpr float kTargetRespawnDelay = 0.8f;
    static constexpr float kDefenseInitialDelay = 1.0f;
    static constexpr float kDefenseRespawnDelay = 1.2f;

private:
    TutorialDefenseShot PlanDefenseShot(const FirstPersonGame& player) const;
    void RemoveTrainingMissile(FirstPersonGame& player);
    void SpawnTrainingMissile(FirstPersonGame& player);
    void MoveTrainingMissile(float seconds, FirstPersonGame& player);
    int CountActiveTargets(const FirstPersonGame& player) const;

    BattleCombatConfig config_{};
    TutorialStep step_ = TutorialStep::VisualLink;
    float targetRespawnRemaining_ = kTargetRespawnDelay;
    float defenseSpawnRemaining_ = 0.0f;
    bool missileActive_ = false;
    std::optional<TutorialDefenseShot> defenseShot_;
    std::optional<TutorialProjectileImpact> projectileImpact_;
    Vector3 missilePosition_{};
    Vector3 previousMissilePosition_{};
    Vector3 missileDirection_{0.0f, 0.0f, -1.0f};
    Vector3 missileTurnStartDirection_{0.0f, 0.0f, -1.0f};
    Vector3 missileTargetPosition_{};
    float missileTurnElapsed_ = 0.0f;
    enum class MissileFlightState { Outbound, Turning, BaseRun, DirectApproach };
    MissileFlightState missileFlightState_ = MissileFlightState::Outbound;
};
