#pragma once

#include "Data/BattleCombatConfig.h"
#include "Gameplay/Combat/BattleProjectileType.h"

#include <optional>

enum class ProjectileFlightRule { BaseAttackTurn, StraightLine, Weaving };

struct BattleProjectileDefinition {
    ProjectileFlightRule flightRule = ProjectileFlightRule::StraightLine;
    float speed = 0.0f;
    float radius = 0.0f;
    float oscillationAmplitude = 0.0f;
    float oscillationFrequency = 0.0f;
    float turnDuration = 0.0f;
    float turnBoundaryZ = 0.0f;
};

constexpr std::optional<ProjectileFlightRule> ProjectileFlightRuleFor(
    BattleProjectileType type) {
    switch (type) {
    case BattleProjectileType::BaseAttackMissile:
        return ProjectileFlightRule::BaseAttackTurn;
    case BattleProjectileType::StraightLineMissile:
    case BattleProjectileType::CrystalSpike:
        return ProjectileFlightRule::StraightLine;
    case BattleProjectileType::WeavingBomb:
    case BattleProjectileType::WeavingBaseAttackBomb:
    case BattleProjectileType::CrystalCube:
        return ProjectileFlightRule::Weaving;
    case BattleProjectileType::MechAttackMissile:
    case BattleProjectileType::EvasiveBomb:
        return std::nullopt;
    }
    return std::nullopt;
}

inline std::optional<BattleProjectileDefinition> FindBattleProjectileDefinition(
    BattleProjectileType type, const ProjectileCombatConfig& config) {
    const auto flightRule = ProjectileFlightRuleFor(type);
    if (!flightRule) return std::nullopt;
    switch (type) {
    case BattleProjectileType::BaseAttackMissile:
        return BattleProjectileDefinition{*flightRule,
            config.missileSpeed, config.missileRadius, 0.0f, 0.0f,
            config.missileTurnDuration, config.missileTurnBoundaryZ};
    case BattleProjectileType::WeavingBomb:
    case BattleProjectileType::WeavingBaseAttackBomb:
        return BattleProjectileDefinition{*flightRule,
            config.bombSpeed, config.bombRadius,
            config.bombOscillationAmplitude,
            config.bombOscillationFrequency};
    case BattleProjectileType::CrystalSpike:
        return BattleProjectileDefinition{*flightRule,
            config.crystalSpikeSpeed, config.crystalSpikeRadius};
    case BattleProjectileType::CrystalCube:
        return BattleProjectileDefinition{*flightRule,
            config.crystalCubeSpeed, config.crystalCubeRadius,
            config.crystalCubeOscillationAmplitude,
            config.crystalCubeOscillationFrequency};
    case BattleProjectileType::MechAttackMissile:
    case BattleProjectileType::StraightLineMissile:
    case BattleProjectileType::EvasiveBomb:
        return std::nullopt;
    }
    return std::nullopt;
}
