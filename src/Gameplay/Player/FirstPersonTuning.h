#pragma once

#include "Data/CombatAltitude.h"

namespace FirstPersonTuning {
// Values ported from the original game's CombatTuning.h.
inline constexpr float kMoveAcceleration = 6.0f;
inline constexpr float kMoveDeceleration = 7.0f;
inline constexpr float kMaximumMoveSpeed = 4.8f;
inline constexpr float kBodyTurnSpeed = 1.8f;
inline constexpr float kPlayerInitialHeight = CombatAltitude::kDefaultOffset;
inline constexpr float kEyeHeight = 4.15f;
inline constexpr float kCockpitStartupBodySinkDistance = 2.6f;
inline constexpr float kCockpitStartupCameraSinkDistance = 0.3f;
inline constexpr float kCockpitStartupArmSinkDistance = 2.8f;
inline constexpr float kSystemOfflineBodySinkDistance = 0.55f;
inline constexpr float kSystemOfflineCameraSinkDistance = 0.10f;
inline constexpr float kSystemOfflineArmSinkDistance = 0.45f;
inline constexpr float kShoulderHeight = 2.85f;
inline constexpr float kShoulderHalfWidth = 1.55f;
inline constexpr float kUpperArmFixedLength = 2.0f;
inline constexpr float kUpperArmModelScale = 0.8f;
inline constexpr float kUpperArmModelShoulderToOriginDistance = 1.2f;
inline constexpr float kPunchChargeElbowOutwardOffset = 1.2f;
inline constexpr float kRocketExtendedElbowRatio = 0.5f;
inline constexpr float kRocketReloadUpperArmFollowStartHeight = 2.0f;
inline constexpr float kReadyFistForwardOffset = 1.85f;
inline constexpr float kPunchChargeTime = 0.55f;
inline constexpr float kPunchChargeRetractDistance = 0.3f;
inline constexpr float kPunchDuration = 0.22f;
inline constexpr float kPunchDistance = 3.0f;
inline constexpr float kPunchConvergenceTargetForwardDistance = 4.4f;
inline constexpr float kPunchRecoveryDuration = 0.3f;
inline constexpr float kRocketChargeFinalForwardOffset = 4.0f;
inline constexpr float kRocketSpeed = 100.0f;
inline constexpr float kRocketMaximumRange = 80.0f;
inline constexpr float kRocketBattlefieldExitMargin = 3.0f;
inline constexpr float kRocketBaseAvoidanceMargin = 0.5f;
inline constexpr float kRocketReturnTurnUpDuration = 0.16f;
inline constexpr float kRocketReturnTurnUpAscentDistance = 2.5f;
inline constexpr float kRocketReturnAscentSpeed = 32.0f;
inline constexpr float kRocketReturnAscentDistance = 16.0f;
inline constexpr float kRocketBaseEvacuationDistance = 16.0f;
inline constexpr float kRocketReturnTurnHomeDuration = 0.16f;
inline constexpr float kRocketReturnFlightSpeed = 75.0f;
inline constexpr float kRocketReturnTrackingTurnSpeed = 10.0f;
inline constexpr float kRocketReturnAlignDuration = 0.18f;
inline constexpr float kRocketReturnDockDuration = 0.30f;
inline constexpr float kRocketReturnEntryHeightAboveShoulder = 9.0f;
inline constexpr float kResearchInstituteColliderRadius = 7.0f;
inline constexpr float kPlayerResearchInstituteCollisionMargin = 0.1f;
inline constexpr float kFistRadius = 0.55f;
inline constexpr float kTargetRadius = 1.25f;
inline constexpr int kPunchDamage = 1;
inline constexpr int kTargetHitPoints = 1;
inline constexpr float kPlayerColliderRadius = 1.35f;
inline constexpr float kPlayerColliderCenterHeight = 1.8f;
inline constexpr float kBattlefieldMinimumX = -24.0f;
inline constexpr float kBattlefieldMaximumX = 24.0f;
inline constexpr float kBattlefieldMinimumZ = -16.0f;
inline constexpr float kBattlefieldMaximumZ = 42.0f;
inline constexpr float kMouseLookSensitivity = 0.0025f;
inline constexpr float kObservationLookSpeedMultiplier = 1.35f;
inline constexpr float kMaximumPitch = 1.15f;
inline constexpr float kCameraFollowResponsiveness = 20.0f;
inline constexpr float kCameraFollowSnapDistance = 3.0f;
inline constexpr float kPunchShakeStrength = 0.12f;
inline constexpr float kPunchShakeDuration = 0.16f;
inline constexpr float kRocketLaunchShakeStrength = 0.07f;
inline constexpr float kRocketLaunchShakeDuration = 0.12f;
inline constexpr float kShakeFrequency = 58.0f;
inline constexpr float kSecondaryShakeFrequencyScale = 1.73f;
inline constexpr float kStepBobMinimumSpeed = 0.1f;
inline constexpr float kStepImpactAmplitude = 0.035f;
inline constexpr float kStepImpactPitch = 0.012f;
inline constexpr float kStepImpactDuration = 0.12f;
}
