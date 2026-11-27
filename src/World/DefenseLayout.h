#pragma once

#include "Math/MathTypes.h"
#include "Data/CombatAltitude.h"

namespace DefenseLayout {
inline constexpr float kWallZ = -16.0f;
inline constexpr float kRearBoundaryZ = -24.0f;
inline constexpr float kWallMinimumX = -24.0f;
inline constexpr float kWallMaximumX = 24.0f;
inline constexpr float kWallMinimumY = 0.0f;
inline constexpr float kWallMaximumY = 12.0f;
inline constexpr float WallMaximumY(float combatAltitudeOffset) {
    return kWallMaximumY + combatAltitudeOffset - CombatAltitude::kDefaultOffset;
}
inline constexpr float kBaseModelScale = 2.0f;
inline constexpr float kBaseRadius = 7.0f * kBaseModelScale;
inline constexpr Vector3 kBasePosition{0.0f, 0.0f, kWallZ - 1.0f - kBaseRadius};
inline constexpr float kProjectileMinimumZ = kBasePosition.z - kBaseRadius - 2.0f;
inline constexpr Vector3 GeneratorPosition(float combatAltitudeOffset) {
    return {0.0f, CombatAltitude::kGeneratorRelativeY +
        combatAltitudeOffset, kWallZ};
}
inline constexpr Vector3 kGeneratorPosition =
    GeneratorPosition(CombatAltitude::kDefaultOffset);
inline constexpr float kGeneratorRadius = 1.25f;
inline constexpr float kBarrierFadeDuration = 1.0f;
inline constexpr float kShockwaveDuration = 0.4f;
inline constexpr float kShockwaveMaximumRadius = 80.0f;
}
