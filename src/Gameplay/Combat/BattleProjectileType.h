#pragma once

#include <string_view>

enum class BattleProjectileType {
    BaseAttackMissile,
    WeavingBomb,
    MechAttackMissile,
    StraightLineMissile,
    WeavingBaseAttackBomb,
    EvasiveBomb,
    CrystalSpike,
    CrystalCube
};

constexpr bool IsShieldBlockedBomb(BattleProjectileType type) {
    return type == BattleProjectileType::WeavingBomb ||
        type == BattleProjectileType::WeavingBaseAttackBomb ||
        type == BattleProjectileType::CrystalCube;
}

constexpr std::string_view BattleProjectileName(BattleProjectileType type) {
    switch (type) {
    case BattleProjectileType::BaseAttackMissile:
        return "Base-Attack Missile";
    case BattleProjectileType::WeavingBomb:
        return "Weaving Bomb";
    case BattleProjectileType::MechAttackMissile:
        return "Mech-Attack Missile";
    case BattleProjectileType::StraightLineMissile:
        return "Straight-Line Missile";
    case BattleProjectileType::WeavingBaseAttackBomb:
        return "Weaving Base-Attack Bomb";
    case BattleProjectileType::EvasiveBomb:
        return "Evasive Bomb";
    case BattleProjectileType::CrystalSpike:
        return "Boss Crystal Spike";
    case BattleProjectileType::CrystalCube:
        return "Boss Crystal Cube";
    }
    return "Unknown Projectile";
}

constexpr std::string_view BattleProjectileCode(BattleProjectileType type) {
    switch (type) {
    case BattleProjectileType::BaseAttackMissile: return "BAM";
    case BattleProjectileType::WeavingBomb: return "WB";
    case BattleProjectileType::MechAttackMissile: return "MAM";
    case BattleProjectileType::StraightLineMissile: return "SLM";
    case BattleProjectileType::WeavingBaseAttackBomb: return "WBB";
    case BattleProjectileType::EvasiveBomb: return "EB";
    case BattleProjectileType::CrystalSpike: return "Crystal Spike";
    case BattleProjectileType::CrystalCube: return "Crystal Cube";
    }
    return "Unknown";
}


