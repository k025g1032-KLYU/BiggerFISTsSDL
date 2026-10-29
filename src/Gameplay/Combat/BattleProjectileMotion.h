#pragma once

#include "Gameplay/Combat/BattleProjectileDefinition.h"
#include "Math/MathTypes.h"

#include <cmath>

enum class ProjectileAimPlane { Full3D, Horizontal };

inline Vector3 DirectionToProjectileTarget(const Vector3& from,
    const Vector3& target, ProjectileAimPlane plane) {
    const Vector3 delta{target.x - from.x,
        plane == ProjectileAimPlane::Horizontal ? 0.0f : target.y - from.y,
        target.z - from.z};
    const float length = std::sqrt(delta.x * delta.x + delta.y * delta.y +
        delta.z * delta.z);
    return length > 0.00001f
        ? Vector3{delta.x / length, delta.y / length, delta.z / length}
        : Vector3{0.0f, 0.0f, -1.0f};
}

inline Vector3 ProjectilePositionForFlight(const Vector3& forwardPosition,
    const Vector3& direction, float age, float phase,
    const BattleProjectileDefinition& definition) {
    if (definition.flightRule != ProjectileFlightRule::Weaving)
        return forwardPosition;
    const float offset = std::sin(age * definition.oscillationFrequency +
        phase) * definition.oscillationAmplitude;
    return {forwardPosition.x - direction.z * offset, forwardPosition.y,
        forwardPosition.z + direction.x * offset};
}
