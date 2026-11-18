#pragma once

#include "Game/FirstPersonGame.h"

#include <algorithm>

inline Vector3 GetPresentedFistPosition(const FirstPersonGame& game,
    const PunchArm& arm, float interpolationAlpha) {
    const float alpha = std::clamp(interpolationAlpha, 0.0f, 1.0f);
    const Vector3& previous = arm.GetPreviousFistPosition();
    const Vector3& current = arm.GetFistPosition();
    Vector3 position{
        previous.x + (current.x - previous.x) * alpha,
        previous.y + (current.y - previous.y) * alpha,
        previous.z + (current.z - previous.z) * alpha};
    if (game.GetUltimateState() == UltimateState::Forming &&
        arm.GetState() == PunchArmState::Charged &&
        arm.GetAttackType() == PunchArmAttackType::RocketPunch) {
        const Vector3 target = game.GetUltimateFormationPosition();
        const float ratio = game.GetUltimateFormationRatio();
        position.x += (target.x - position.x) * ratio;
        position.y += (target.y - position.y) * ratio;
        position.z += (target.z - position.z) * ratio;
    }
    return position;
}
