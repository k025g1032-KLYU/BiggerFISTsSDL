#include "Data/BattleCombatConfig.h"
#include "Gameplay/Combat/BattleBoss.h"
#include "Collision/Collision.h"
#include "Gameplay/Player/FirstPersonTuning.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <numbers>
#include <utility>
#include <vector>

namespace {
constexpr float kStep = 1.0f / 60.0f;

bool HasAttack(const std::vector<BossAttackEvent>& attacks, BossAttackType type) {
    return std::any_of(attacks.begin(), attacks.end(),
        [type](const BossAttackEvent& event) { return event.type == type; });
}
}

int main(int argc, char** argv) {
    if (argc != 2) {
        return 1;
    }
    BattleCombatConfig config;
    std::string error;
    if (!LoadBattleCombatConfig(std::filesystem::path(argv[1]), config, error)) {
        std::printf("FAIL: %s\n", error.c_str());
        return 1;
    }
    BattleBoss boss(config.boss);
    const Vector3 player{0.0f, 1.7f, 18.0f};
    const BossVisualPose initialPose = boss.GetVisualPose();
    if (std::abs(initialPose.rootRotation.x + 1.570796327f) > 0.001f ||
        boss.GetNeedlePose() != BossNeedlePose::ChargeForm ||
        std::abs(initialPose.cones[0].translation.x) > 0.001f ||
        std::abs(initialPose.coreRotation.x - 1.570796327f) > 0.001f ||
        std::abs(initialPose.spikes[0].translation.x -
            config.boss.crystalHaloRadius) > 0.001f ||
        std::abs(initialPose.spikes[0].translation.z -
            config.boss.crystalHaloBackOffset) > 0.001f) {
        std::puts("FAIL: original Boss entrance, cone or crystal local pose changed");
        return 1;
    }
    BattleBoss poseBoss(config.boss);
    poseBoss.Reset({0.0f, config.boss.hoverHeight, 34.5f});
    poseBoss.BeginBehavior(BossMode::Idle);
    const Vector3 distantPlayer{0.0f, 1.7f, 0.0f};
    const auto settlePose = [&] {
        for (int step = 0; step < 90; ++step)
            poseBoss.Update(kStep, distantPlayer);
    };
    const auto near = [](float actual, float expected) {
        return std::abs(actual - expected) < 0.001f;
    };
    const auto nearAngle = [](float actual, float expected) {
        return std::abs(std::remainder(actual - expected,
            2.0f * std::numbers::pi_v<float>)) < 0.001f;
    };
    settlePose();
    BossVisualPose calibratedPose = poseBoss.GetVisualPose();
    if (!nearAngle(calibratedPose.cones[0].rotation.y, -0.70f) ||
        !nearAngle(calibratedPose.cones[1].rotation.y, 0.70f) ||
        !nearAngle(calibratedPose.cones[2].rotation.x, -0.72f)) {
        std::puts("FAIL: original Boss Spread cone local rotations changed");
        return 1;
    }
    poseBoss.CyclePracticeNeedlePose();
    settlePose();
    calibratedPose = poseBoss.GetVisualPose();
    if (!near(calibratedPose.cones[0].translation.x, 2.10f) ||
        !near(calibratedPose.cones[1].translation.x, -2.10f) ||
        !near(calibratedPose.cones[2].translation.y, -2.10f) ||
        !near(calibratedPose.cones[0].translation.z, 2.50f) ||
        !nearAngle(calibratedPose.cones[0].rotation.y,
            std::numbers::pi_v<float> / 18.0f)) {
        std::puts("FAIL: original Boss Needle Strike local pose changed");
        return 1;
    }
    poseBoss.CyclePracticeNeedlePose();
    settlePose();
    calibratedPose = poseBoss.GetVisualPose();
    if (!nearAngle(calibratedPose.coreRotation.x,
            std::numbers::pi_v<float> * 0.5f) ||
        !near(calibratedPose.cones[0].translation.x, 0.0f) ||
        !nearAngle(calibratedPose.cones[1].rotation.y, 0.0f)) {
        std::puts("FAIL: original Boss Charge Form local pose changed");
        return 1;
    }
    poseBoss.CyclePracticeNeedlePose();
    settlePose();
    calibratedPose = poseBoss.GetVisualPose();
    if (!near(calibratedPose.cones[0].translation.x, 1.0f) ||
        !near(calibratedPose.cones[1].translation.x, -1.0f) ||
        !nearAngle(calibratedPose.cones[0].rotation.y,
            std::numbers::pi_v<float> - 0.70f) ||
        !nearAngle(calibratedPose.cones[1].rotation.y,
            std::numbers::pi_v<float> + 0.70f) ||
        !nearAngle(calibratedPose.coreRotation.x, 0.0f)) {
        std::puts("FAIL: original Boss Cruise local pose changed");
        return 1;
    }
    poseBoss.Reset({0.0f, config.boss.hoverHeight, 34.5f});
    for (int step = 0; step < 240; ++step)
        poseBoss.Update(kStep, distantPlayer);
    const float expectedHaloAngle = std::remainder(
        240.0f * kStep * config.boss.crystalHaloRotationSpeed,
        2.0f * std::numbers::pi_v<float>);
    if (!near(poseBoss.GetVisualPose().crystalAngle, expectedHaloAngle)) {
        std::puts("FAIL: Boss crystal halo did not wrap like the original");
        return 1;
    }
    BattleBoss visualBoss(config.boss);
    visualBoss.Reset({0.0f, config.boss.hoverHeight, 34.5f});
    visualBoss.BeginBehavior(BossMode::Idle);
    for (int step = 0; step < 60; ++step)
        visualBoss.Update(kStep, player);
    const float coreBeforeCharge = visualBoss.GetVisualPose().coreRotation.x;
    visualBoss.BeginBehavior(BossMode::Charge);
    visualBoss.Update(kStep, player);
    const float blendedCore = visualBoss.GetVisualPose().coreRotation.x;
    const float drawMidCore = visualBoss.GetInterpolatedVisualPose(0.5f)
        .coreRotation.x;
    const float expectedCore = coreBeforeCharge +
        (1.570796327f - coreBeforeCharge) *
            kStep * config.boss.poseBlendSpeed;
    if (blendedCore <= coreBeforeCharge ||
        blendedCore >= 1.570796327f ||
        std::abs(drawMidCore - (coreBeforeCharge + blendedCore) * 0.5f) >
            0.001f ||
        std::abs(blendedCore - expectedCore) > 0.001f) {
        std::puts("FAIL: Boss core skipped its fixed-step pose blend");
        return 1;
    }
    visualBoss.BeginBehavior(BossMode::Cruise);
    for (int step = 0; step < 20; ++step)
        visualBoss.Update(kStep, player);
    visualBoss.BeginBehavior(BossMode::SpreadCounter);
    const float spreadStartYaw = visualBoss.GetVisualPose().cones[0].rotation.y;
    for (int step = 0; step < 7; ++step) {
        visualBoss.Update(kStep, player);
    }
    const float spreadMidYaw = visualBoss.GetVisualPose().cones[0].rotation.y;
    const float shortestTurn = std::remainder(-0.7f - spreadStartYaw,
        2.0f * std::numbers::pi_v<float>);
    const float expectedMidYaw = spreadStartYaw + shortestTurn *
        (7.0f * kStep / config.boss.spreadWindupDuration);
    if (std::abs(spreadMidYaw - expectedMidYaw) > 0.001f ||
        std::abs(spreadMidYaw + 0.7f) < 0.1f) {
        std::puts("FAIL: Boss spread windup skipped its midpoint pose");
        return 1;
    }
    for (int step = 0; step < 35; ++step) {
        visualBoss.Update(kStep, player);
    }
    if (std::abs(visualBoss.GetVisualPose().spreadSpin -
            config.boss.spreadRotationCount *
                std::numbers::pi_v<float>) > 0.001f) {
        std::puts("FAIL: Boss Spread Burst did not make three turns");
        return 1;
    }
    for (int step = 0; step < 40; ++step) {
        visualBoss.Update(kStep, player);
    }
    if (std::abs(visualBoss.GetVisualPose().spreadSpin) > 0.001f) {
        std::puts("FAIL: Boss Spread Burst kept spinning after release");
        return 1;
    }
    visualBoss.Reset({0.0f, config.boss.hoverHeight, 34.5f});
    if (std::abs(visualBoss.GetVisualPose().cones[0].rotation.y -
            initialPose.cones[0].rotation.y) > 0.001f ||
        std::abs(visualBoss.GetVisualPose().coreRotation.x -
            initialPose.coreRotation.x) > 0.001f) {
        std::puts("FAIL: Boss visual pose did not reset");
        return 1;
    }
    for (int step = 0; step < 180; ++step) {
        boss.Update(kStep, player);
    }
    if (boss.GetMode() != BossMode::Idle || boss.GetHitPoints() != 20) {
        std::puts("FAIL: Boss entrance did not finish with full core HP");
        return 1;
    }
    BattleBoss rangedBoss(config.boss);
    rangedBoss.Reset({0.0f, config.boss.hoverHeight, 34.5f});
    rangedBoss.BeginBehavior(BossMode::Idle);
    rangedBoss.Update(kStep, {0.0f, 1.7f, 0.0f});
    const BossVisualPose ringPose = rangedBoss.GetVisualPose();
    if (std::abs(ringPose.spikes[0].translation.y -
            std::sin(ringPose.crystalAngle) *
                config.boss.crystalHaloRadius) > 0.001f) {
        std::puts("FAIL: Boss crystal ring is not in its original local XY plane");
        return 1;
    }
    bool idleSpikeFired = false;
    for (int step = 0; step < 180; ++step) {
        idleSpikeFired |= HasAttack(rangedBoss.Update(kStep,
            {0.0f, 1.7f, 0.0f}), BossAttackType::CrystalSpike);
    }
    if (!idleSpikeFired) {
        std::puts("FAIL: Boss Idle did not launch a crystal spike");
        return 1;
    }
    BossCombatConfig cruiseConfig = config.boss;
    cruiseConfig.farBoxerWeight = 0.0f;
    cruiseConfig.farChargeWeight = 0.0f;
    cruiseConfig.farRangedWeight = 0.0f;
    cruiseConfig.farCruiseWeight = 1.0f;
    BattleBoss cruiseBoss(cruiseConfig);
    cruiseBoss.Reset({0.0f, cruiseConfig.hoverHeight, 34.5f});
    cruiseBoss.BeginBehavior(BossMode::Idle);
    bool enteredCruise = false;
    bool finishedCruise = false;
    bool movedAcrossField = false;
    for (int step = 0; step < 480; ++step) {
        cruiseBoss.Update(kStep, {0.0f, 1.7f, 0.0f});
        enteredCruise |= cruiseBoss.GetMode() == BossMode::Cruise;
        finishedCruise |= enteredCruise && cruiseBoss.GetMode() == BossMode::Idle;
        movedAcrossField |= cruiseBoss.GetPosition().x < -4.0f ||
            cruiseBoss.GetPosition().x > 4.0f;
    }
    if (!enteredCruise || !finishedCruise || !movedAcrossField) {
        std::puts("FAIL: weighted Cruise action did not relocate and return to Idle");
        return 1;
    }
    BossCombatConfig dodgeConfig = config.boss;
    dodgeConfig.idleDecisionInterval = 10.0f;
    BattleBoss dodgeBoss(dodgeConfig);
    dodgeBoss.Reset({0.0f, dodgeConfig.hoverHeight, 12.0f});
    dodgeBoss.BeginBehavior(BossMode::Idle);
    const Vector3 farPlayer{0.0f, 1.7f, 0.0f};
    BossPlayerThreat threat;
    threat.isRocketCharged[0] = true;
    for (int step = 0; step < 12; ++step) {
        dodgeBoss.Update(kStep, farPlayer, threat);
        if (dodgeBoss.DidBeginRocketDodgeThisStep()) {
            std::puts("FAIL: Boss dodged without a charged Rocket aim");
            return 1;
        }
    }
    threat.isChargedRocketAimedAtCore[0] = true;
    for (int step = 0; step < 4; ++step) {
        dodgeBoss.Update(kStep, farPlayer, threat);
    }
    threat.isChargedRocketAimedAtCore[0] = false;
    dodgeBoss.Update(kStep, farPlayer, threat);
    threat.isChargedRocketAimedAtCore[0] = true;
    bool beganDodge = false;
    for (int step = 0; step < 12; ++step) {
        dodgeBoss.Update(kStep, farPlayer, threat);
        beganDodge |= dodgeBoss.DidBeginRocketDodgeThisStep();
    }
    if (!beganDodge || !dodgeBoss.IsRocketDodging()) {
        std::puts("FAIL: Boss did not dodge a sustained charged Rocket aim");
        return 1;
    }
    const float dodgeStartX = dodgeBoss.GetPosition().x;
    for (int step = 0; step < 12; ++step) {
        dodgeBoss.Update(kStep, farPlayer, threat);
    }
    if (std::abs(dodgeBoss.GetPosition().x - dodgeStartX) < 0.2f) {
        std::puts("FAIL: Boss Rocket dodge did not move sideways");
        return 1;
    }
    for (int step = 0; step < 120; ++step) {
        dodgeBoss.Update(kStep, farPlayer, threat);
        if (dodgeBoss.DidBeginRocketDodgeThisStep()) {
            std::puts("FAIL: one charged Rocket caused repeated Boss dodges");
            return 1;
        }
    }
    threat.isRocketCharged[0] = false;
    threat.isChargedRocketAimedAtCore[0] = false;
    dodgeBoss.Update(kStep, farPlayer, threat);
    threat.isRocketCharged[0] = true;
    threat.isChargedRocketAimedAtCore[0] = true;
    bool dodgedNewCharge = false;
    for (int step = 0; step < 12; ++step) {
        dodgeBoss.Update(kStep, farPlayer, threat);
        dodgedNewCharge |= dodgeBoss.DidBeginRocketDodgeThisStep();
    }
    if (!dodgedNewCharge) {
        std::puts("FAIL: Boss did not react to a new charged Rocket");
        return 1;
    }
    BattleBoss incomingBoss(dodgeConfig);
    incomingBoss.Reset({0.0f, dodgeConfig.hoverHeight, 12.0f});
    incomingBoss.BeginBehavior(BossMode::Idle);
    BossPlayerThreat incoming;
    incoming.hasIncomingRocketPunch = true;
    incomingBoss.Update(kStep, player, incoming);
    if (!incomingBoss.DidBeginRocketDodgeThisStep()) {
        std::puts("FAIL: Boss did not react to an incoming Rocket Punch");
        return 1;
    }
    BattleBoss boxerDodge(dodgeConfig);
    boxerDodge.Reset({0.0f, dodgeConfig.hoverHeight, 12.0f});
    boxerDodge.BeginBehavior(BossMode::Boxer);
    threat.isRocketCharged[0] = true;
    for (int step = 0; step < 12; ++step) {
        boxerDodge.Update(kStep, player, threat);
    }
    if (!boxerDodge.IsRocketDodging()) {
        std::puts("FAIL: Boxer did not evade a sustained charged Rocket aim");
        return 1;
    }
    BattleBoss punchDodge(dodgeConfig);
    punchDodge.Reset({0.0f, dodgeConfig.hoverHeight, 12.0f});
    punchDodge.BeginBehavior(BossMode::Boxer);
    BossPlayerThreat chargedPunch;
    chargedPunch.isPunchCharged[0] = true;
    for (int step = 0; step < 5; ++step) {
        if (step == 3) chargedPunch.isPunchCharged[1] = true;
        punchDodge.Update(kStep, player, chargedPunch);
    }
    if (punchDodge.IsRocketDodging()) {
        std::puts("FAIL: Boxer evaded a charged Punch before its warning delay");
        return 1;
    }
    punchDodge.Update(kStep, player, chargedPunch);
    if (!punchDodge.IsRocketDodging()) {
        std::puts("FAIL: Boxer did not evade 0.1 seconds after Punch fully charged");
        return 1;
    }
    BattleBoss secondArmDodge(dodgeConfig);
    secondArmDodge.Reset({0.0f, dodgeConfig.hoverHeight, 12.0f});
    BossPlayerThreat secondArmThreat;
    secondArmThreat.isPunchCharged[0] = true;
    secondArmDodge.Update(kStep, player, secondArmThreat);
    secondArmDodge.BeginBehavior(BossMode::Boxer);
    secondArmThreat.isPunchCharged[1] = true;
    for (int step = 0; step < 5; ++step) {
        secondArmDodge.Update(kStep, player, secondArmThreat);
    }
    if (secondArmDodge.IsRocketDodging()) {
        std::puts("FAIL: Boxer evaded before the second Punch warning elapsed");
        return 1;
    }
    secondArmDodge.Update(kStep, player, secondArmThreat);
    if (!secondArmDodge.IsRocketDodging()) {
        std::puts("FAIL: Boxer ignored the second arm becoming fully charged");
        return 1;
    }
    for (int step = 0; step < 24; ++step) {
        punchDodge.Update(kStep, player, chargedPunch);
    }
    const Vector3 postDodgePlayer{
        punchDodge.GetPosition().x, 1.7f,
        punchDodge.GetPosition().z + 6.0f};
    bool attackedAfterDodge = false;
    for (int step = 0; step < 34; ++step) {
        punchDodge.Update(kStep, postDodgePlayer, chargedPunch);
        attackedAfterDodge |= punchDodge.DidBeginStrikeThisStep();
    }
    if (!attackedAfterDodge) {
        std::puts("FAIL: Boxer did not resume its attack with post-dodge progress");
        return 1;
    }
    BattleBoss pressureBoss(config.boss);
    pressureBoss.Reset({0.0f, config.boss.hoverHeight, 20.0f});
    pressureBoss.BeginBehavior(BossMode::Idle);
    pressureBoss.Update(kStep, {0.0f, 1.7f, 0.0f});
    for (int step = 0; step < 30; ++step) {
        pressureBoss.Update(kStep, player);
    }
    if (pressureBoss.GetMode() != BossMode::SpreadCounter) {
        std::puts("FAIL: nearby player did not trigger Spread Counter");
        return 1;
    }
    BattleBoss noPressureBoss(config.boss);
    noPressureBoss.Reset({0.0f, config.boss.hoverHeight, 20.0f});
    noPressureBoss.BeginBehavior(BossMode::Idle);
    for (int step = 0; step < 30; ++step) {
        noPressureBoss.Update(kStep, player);
    }
    if (noPressureBoss.GetMode() == BossMode::SpreadCounter) {
        std::puts("FAIL: Boss used Spread Burst without first arming at range");
        return 1;
    }
    BattleBoss resetPressureBoss(config.boss);
    resetPressureBoss.Reset({0.0f, config.boss.hoverHeight, 20.0f});
    resetPressureBoss.BeginBehavior(BossMode::Idle);
    resetPressureBoss.Update(kStep, {0.0f, 1.7f, 0.0f});
    for (int step = 0; step < 15; ++step) {
        resetPressureBoss.Update(kStep, player);
    }
    resetPressureBoss.BeginBehavior(BossMode::Cruise);
    resetPressureBoss.BeginBehavior(BossMode::Idle);
    for (int step = 0; step < 15; ++step) {
        resetPressureBoss.Update(kStep, player);
    }
    if (resetPressureBoss.GetMode() == BossMode::SpreadCounter) {
        std::puts("FAIL: Spread pressure persisted after leaving Idle");
        return 1;
    }
    BattleBoss hitPressureBoss(config.boss);
    hitPressureBoss.Reset({0.0f, config.boss.hoverHeight, 20.0f});
    hitPressureBoss.BeginBehavior(BossMode::Idle);
    if (!hitPressureBoss.ReceiveHit(1) || !hitPressureBoss.ReceiveHit(1)) {
        std::puts("FAIL: Boss did not accept two core hits");
        return 1;
    }
    hitPressureBoss.Update(kStep, player);
    if (hitPressureBoss.GetMode() != BossMode::SpreadCounter) {
        std::puts("FAIL: two quick core hits did not trigger Spread Counter");
        return 1;
    }
    BattleBoss expiredPressureBoss(config.boss);
    expiredPressureBoss.Reset({0.0f, config.boss.hoverHeight, 20.0f});
    expiredPressureBoss.BeginBehavior(BossMode::Idle);
    expiredPressureBoss.ReceiveHit(1);
    for (int step = 0; step < 80; ++step) {
        expiredPressureBoss.Update(kStep, player);
    }
    expiredPressureBoss.ReceiveHit(1);
    expiredPressureBoss.Update(kStep, player);
    if (expiredPressureBoss.GetMode() == BossMode::SpreadCounter) {
        std::puts("FAIL: core hits outside the pressure window triggered Spread Counter");
        return 1;
    }
    BattleBoss burstCooldownBoss(config.boss);
    burstCooldownBoss.Reset({0.0f, config.boss.hoverHeight, 20.0f});
    burstCooldownBoss.BeginBehavior(BossMode::SpreadCounter);
    int burstCount = 0;
    for (int step = 0; step < 145; ++step) {
        burstCount += HasAttack(burstCooldownBoss.Update(kStep, player),
            BossAttackType::SpreadBurst) ? 1 : 0;
    }
    if (burstCount != 1 || burstCooldownBoss.GetMode() != BossMode::Idle) {
        std::puts("FAIL: Spread Burst did not release once and finish recovery");
        return 1;
    }
    burstCooldownBoss.Update(kStep, {0.0f, 1.7f, 0.0f});
    const Vector3 beforeReposition = burstCooldownBoss.GetPosition();
    for (int step = 0; step < 50; ++step) {
        burstCount += HasAttack(burstCooldownBoss.Update(kStep, player),
            BossAttackType::SpreadBurst) ? 1 : 0;
    }
    if (burstCount != 1 ||
        std::hypot(burstCooldownBoss.GetPosition().x - beforeReposition.x,
            burstCooldownBoss.GetPosition().z - beforeReposition.z) < 2.0f) {
        std::puts("FAIL: Spread Burst cooldown did not cause a side reposition");
        return 1;
    }
    BossCombatConfig repeatConfig = config.boss;
    repeatConfig.idleDecisionInterval = 0.05f;
    repeatConfig.idleNoActionRetryInterval = 0.05f;
    repeatConfig.needleComboRepeatCheckInterval = 0.05f;
    repeatConfig.needleComboRepeatChance = 1.0f;
    repeatConfig.nearBoxerWeight = 0.0f;
    repeatConfig.nearChargeWeight = 0.0f;
    repeatConfig.nearRangedWeight = 0.0f;
    repeatConfig.nearCruiseWeight = 0.0f;
    BattleBoss repeatBoss(repeatConfig);
    repeatBoss.Reset({0.0f, repeatConfig.hoverHeight, 20.0f});
    repeatBoss.BeginBehavior(BossMode::Idle);
    repeatBoss.ReceiveHit(repeatConfig.coreHitPoints / 2);
    repeatBoss.Update(kStep, player);
    if (repeatBoss.GetMode() != BossMode::NeedleCombo) {
        std::puts("FAIL: half-HP Needle Combo did not start");
        return 1;
    }
    repeatBoss.BeginBehavior(BossMode::Idle);
    for (int step = 0; step < 6; ++step) {
        repeatBoss.Update(kStep, player);
    }
    if (repeatBoss.GetMode() != BossMode::NeedleCombo) {
        std::puts("FAIL: used Needle Combo was not eligible for a later repeat");
        return 1;
    }
    boss.BeginBehavior(BossMode::Charge);
    bool chargeHit = false;
    for (int step = 0; step < 120; ++step) {
        chargeHit |= HasAttack(boss.Update(kStep, player),
            BossAttackType::ChargeImpact);
    }
    if (!chargeHit) {
        std::puts("FAIL: Boss charge did not register swept player contact");
        return 1;
    }
    BattleBoss chargeSequence(config.boss);
    chargeSequence.Reset({0.0f, config.boss.hoverHeight, 34.5f});
    chargeSequence.BeginBehavior(BossMode::Charge);
    const Vector3 chargeTarget{0.0f, player.y, 18.0f};
    std::array<std::uint64_t, 3> chargeIds{};
    int chargeIdCount = 0;
    int chargeLaunches = 0;
    bool sawPullback = false;
    bool chargeTipAligned = true;
    bool chargeBodyAvailable = true;
    for (int step = 0; step < 700; ++step) {
        const Vector3 before = chargeSequence.GetPosition();
        const auto events = chargeSequence.Update(kStep, chargeTarget);
        chargeLaunches += chargeSequence.DidBeginChargeThisStep() ? 1 : 0;
        if (step < 50 && chargeSequence.GetPosition().z > before.z + 0.01f) {
            sawPullback = true;
        }
        for (const BossAttackEvent& event : events) {
            if (event.type != BossAttackType::ChargeImpact) continue;
            if (chargeIdCount == 0 ||
                chargeIds[chargeIdCount - 1] != event.attackId) {
                if (chargeIdCount < 3) {
                    chargeIds[chargeIdCount++] = event.attackId;
                }
            }
            const Vector3 direction = chargeSequence.GetChargeDirection();
            const Vector3 current = chargeSequence.GetPosition();
            const Vector3 previous = chargeSequence.GetPreviousPosition();
            chargeTipAligned &=
                std::abs(event.radius - config.boss.chargeTipRadius) <
                    0.0001f &&
                std::hypot(event.position.x - current.x -
                        direction.x * config.boss.chargeTipOffset,
                    event.position.y - current.y,
                    event.position.z - current.z -
                        direction.z * config.boss.chargeTipOffset) < 0.002f &&
                std::hypot(event.previousPosition.x - previous.x -
                        direction.x * config.boss.chargeTipOffset,
                    event.previousPosition.y - previous.y,
                    event.previousPosition.z - previous.z -
                        direction.z * config.boss.chargeTipOffset) < 0.002f;
            chargeBodyAvailable &= HasAttack(events,
                BossAttackType::ChargeBodyContact);
        }
        if (chargeIdCount == 3 &&
            chargeSequence.GetMode() == BossMode::Idle) break;
    }
    if (!sawPullback || !chargeTipAligned || !chargeBodyAvailable ||
        chargeIdCount != config.boss.chargeSequenceCount ||
        chargeLaunches != config.boss.chargeSequenceCount ||
        chargeSequence.GetMode() != BossMode::Idle) {
        std::printf("FAIL: original Boss charge pullback, tip, body or repeat sequence pullback=%d tip=%d body=%d ids=%d mode=%d position=(%.2f,%.2f,%.2f)\n",
            sawPullback, chargeTipAligned, chargeBodyAvailable,
            chargeIdCount, static_cast<int>(chargeSequence.GetMode()),
            chargeSequence.GetPosition().x, chargeSequence.GetPosition().y,
            chargeSequence.GetPosition().z);
        return 1;
    }
    BattleBoss interruptedCharge(config.boss);
    interruptedCharge.Reset({0.0f, config.boss.hoverHeight, 34.5f});
    interruptedCharge.BeginBehavior(BossMode::Charge);
    bool registeredTip = false;
    for (int step = 0; step < 180 && !registeredTip; ++step) {
        for (const BossAttackEvent& event :
                interruptedCharge.Update(kStep, chargeTarget)) {
            if (event.type == BossAttackType::ChargeImpact) {
                registeredTip = interruptedCharge.RegisterChargeTipHit(
                    event.attackId);
                if (interruptedCharge.RegisterChargeTipHit(event.attackId)) {
                    std::puts("FAIL: repeated Boss charge tip hit registered twice");
                    return 1;
                }
            }
        }
    }
    for (int step = 0; step < 30; ++step) {
        interruptedCharge.Update(kStep, chargeTarget);
    }
    if (!registeredTip ||
        interruptedCharge.GetMode() != BossMode::Idle) {
        std::puts("FAIL: Boss tip hit did not end the charge sequence");
        return 1;
    }
    BattleBoss bodyOnlyCharge(config.boss);
    bodyOnlyCharge.Reset({0.0f, config.boss.hoverHeight, 34.5f});
    bodyOnlyCharge.BeginBehavior(BossMode::Charge);
    bool registeredBody = false;
    for (int step = 0; step < 120 && !registeredBody; ++step) {
        for (const BossAttackEvent& event :
                bodyOnlyCharge.Update(kStep, chargeTarget)) {
            if (event.type != BossAttackType::ChargeBodyContact) continue;
            registeredBody = bodyOnlyCharge.RegisterChargeBodyContact(
                event.attackId);
            if (bodyOnlyCharge.RegisterChargeBodyContact(event.attackId)) {
                std::puts("FAIL: repeated Boss body contact registered twice");
                return 1;
            }
        }
    }
    if (!registeredBody || bodyOnlyCharge.GetMode() != BossMode::Charge) {
        std::puts("FAIL: body push incorrectly ended Boss charge");
        return 1;
    }
    boss.Reset({0.0f, config.boss.hoverHeight, 20.0f});
    boss.BeginBehavior(BossMode::Boxer);
    bool boxerHit = false;
    std::uint64_t boxerAttackId = 0;
    int boxerWindowSteps = 0;
    bool sweptMovingPlayer = false;
    bool boxerWindupVisible = false;
    bool boxerRecoveryVisible = false;
    bool boxerTipMatchedPose = true;
    Vector3 firstBoxerWindupRoot{};
    float boxerWindupDisplacement = 0.0f;
    bool boxerCueBeforeHit = false;
    int boxerCueCount = 0;
    for (int step = 0; step < 180; ++step) {
        const bool hadBoxerHit = boxerHit;
        const auto events = boss.Update(kStep, player);
        if (boss.DidBeginStrikeThisStep()) {
            ++boxerCueCount;
            boxerCueBeforeHit |= !boxerHit && events.empty();
        }
        for (const BossAttackEvent& event : events) {
            if (event.type != BossAttackType::BoxerStrike) {
                continue;
            }
            boxerHit = true;
            if (boxerAttackId == 0) {
                boxerAttackId = event.attackId;
            }
            if (event.attackId == boxerAttackId) {
                ++boxerWindowSteps;
                const BossVisualPose strikePose = boss.GetVisualPose();
                const Vector3& local = strikePose.cones[0].rootTranslation;
                const float sine = std::sin(strikePose.rootRotation.y);
                const float cosine = std::cos(strikePose.rootRotation.y);
                const Vector3 root{
                    boss.GetPosition().x + local.x * cosine +
                        local.z * sine,
                    boss.GetPosition().y + local.y,
                    boss.GetPosition().z - local.x * sine +
                        local.z * cosine};
                const float strikeYaw = strikePose.rootRotation.y -
                    std::numbers::pi_v<float>;
                const Vector3 target{
                    boss.GetPosition().x + std::sin(strikeYaw) *
                        config.boss.boxerStrikeOffset,
                    boss.GetPosition().y,
                    boss.GetPosition().z + std::cos(strikeYaw) *
                        config.boss.boxerStrikeOffset};
                const Vector3 delta{target.x - root.x,
                    target.y - root.y, target.z - root.z};
                const float length = std::hypot(delta.x, delta.y, delta.z);
                const Vector3 expectedTip = length > 0.00001f
                    ? Vector3{root.x + delta.x / length *
                            config.boss.needleTipOffset,
                        root.y + delta.y / length *
                            config.boss.needleTipOffset,
                        root.z + delta.z / length *
                            config.boss.needleTipOffset}
                    : Vector3{root.x + std::sin(strikeYaw) *
                            config.boss.needleTipOffset,
                        root.y,
                        root.z + std::cos(strikeYaw) *
                            config.boss.needleTipOffset};
                const float tipDifference = std::hypot(
                    event.position.x - expectedTip.x,
                    event.position.y - expectedTip.y,
                    event.position.z - expectedTip.z);
                boxerTipMatchedPose &= tipDifference < 0.002f;
            }
            sweptMovingPlayer |= Collision::SweepSphereAgainstMovingSphere(
                event.previousPosition, event.position, event.radius,
                {0.0f, 3.5f, 18.0f}, {0.0f, 3.5f, 17.5f},
                FirstPersonTuning::kPlayerColliderRadius).didHit;
        }
        const BossVisualPose pose = boss.GetVisualPose();
        const bool hasStrikeRoot = std::any_of(pose.cones.begin(),
            pose.cones.end(), [](const BossPartPose& cone) {
                return std::abs(cone.rootTranslation.x) > 0.01f ||
                    std::abs(cone.rootTranslation.y) > 0.01f ||
                    std::abs(cone.rootTranslation.z) > 0.01f;
            });
        boxerWindupVisible |= !boxerHit && hasStrikeRoot;
        boxerRecoveryVisible |= hadBoxerHit && events.empty() &&
            hasStrikeRoot;
        if (!boxerHit && hasStrikeRoot) {
            for (const BossPartPose& cone : pose.cones) {
                const Vector3& root = cone.rootTranslation;
                if (std::abs(root.x) <= 0.01f &&
                    std::abs(root.y) <= 0.01f &&
                    std::abs(root.z) <= 0.01f) continue;
                if (firstBoxerWindupRoot.x == 0.0f &&
                    firstBoxerWindupRoot.y == 0.0f &&
                    firstBoxerWindupRoot.z == 0.0f) {
                    firstBoxerWindupRoot = root;
                }
                const float dx = root.x - firstBoxerWindupRoot.x;
                const float dy = root.y - firstBoxerWindupRoot.y;
                const float dz = root.z - firstBoxerWindupRoot.z;
                boxerWindupDisplacement = std::max(
                    boxerWindupDisplacement,
                    std::sqrt(dx * dx + dy * dy + dz * dz));
            }
        }
    }
    if (!boxerHit || boxerAttackId == 0 || boxerWindowSteps < 2 ||
        boxerWindowSteps > 7 || !sweptMovingPlayer ||
        !boxerWindupVisible || !boxerRecoveryVisible ||
        !boxerTipMatchedPose || !boxerCueBeforeHit || boxerCueCount == 0 ||
        boxerWindupDisplacement < 2.5f) {
        std::printf("FAIL: Boxer collision or windup/recovery pose hit=%d id=%llu steps=%d sweep=%d windup=%d recovery=%d tip=%d displacement=%.3f\n",
            boxerHit, static_cast<unsigned long long>(boxerAttackId),
            boxerWindowSteps, sweptMovingPlayer, boxerWindupVisible,
            boxerRecoveryVisible, boxerTipMatchedPose,
            boxerWindupDisplacement);
        return 1;
    }
    BattleBoss boxerFacing(config.boss);
    boxerFacing.Reset({0.0f, config.boss.hoverHeight, 20.0f});
    boxerFacing.BeginBehavior(BossMode::Boxer);
    bool foundBoxerWindup = false;
    for (int step = 0; step < 180; ++step) {
        boxerFacing.Update(kStep, player);
        const BossVisualPose pose = boxerFacing.GetVisualPose();
        if (std::any_of(pose.cones.begin(), pose.cones.end(),
                [](const BossPartPose& cone) {
                    return std::abs(cone.rootTranslation.z) > 0.01f;
                })) {
            foundBoxerWindup = true;
            const float strikeYaw = pose.rootRotation.y;
            boxerFacing.Update(kStep, {12.0f, player.y, player.z});
            if (std::abs(std::remainder(
                    boxerFacing.GetVisualPose().rootRotation.y - strikeYaw,
                    6.283185307f)) > 0.001f) {
                std::puts("FAIL: Boxer strike facing followed moving player");
                return 1;
            }
            break;
        }
    }
    if (!foundBoxerWindup) {
        std::puts("FAIL: Boxer never exposed the windup pose");
        return 1;
    }
    BattleBoss entryBoss(config.boss);
    entryBoss.Reset({0.0f, config.boss.hoverHeight, 34.5f});
    entryBoss.BeginBehavior(BossMode::Boxer);
    bool boxerPulledBack = false;
    bool boxerDashed = false;
    for (int step = 0; step < 120; ++step) {
        const float previousZ = entryBoss.GetPosition().z;
        entryBoss.Update(kStep, player);
        boxerPulledBack |= entryBoss.GetPosition().z - previousZ > 0.01f;
        boxerDashed |= previousZ - entryBoss.GetPosition().z > 0.30f;
    }
    if (!boxerPulledBack || !boxerDashed) {
        std::puts("FAIL: Boxer entry lacked pullback or dash");
        return 1;
    }
    if (std::abs(config.boss.boxerEntryTimeout - 8.0f) > 0.001f ||
        std::abs(config.boss.boxerBehaviorDuration - 8.5f) > 0.001f) {
        std::puts("FAIL: original Boxer entry or combat duration changed");
        return 1;
    }
    BattleBoss boxerTiming(config.boss);
    boxerTiming.Reset({0.0f, config.boss.hoverHeight, 20.0f});
    boxerTiming.BeginBehavior(BossMode::Boxer);
    bool startedBoxerCombat = false;
    int ticksSinceFirstStrike = 0;
    bool boxerStayedActiveAtFourSeconds = false;
    bool boxerCruisedAfterDuration = false;
    for (int step = 0; step < 900; ++step) {
        boxerTiming.Update(kStep, player);
        if (!startedBoxerCombat && boxerTiming.DidBeginStrikeThisStep()) {
            startedBoxerCombat = true;
        }
        if (!startedBoxerCombat) continue;
        ++ticksSinceFirstStrike;
        if (ticksSinceFirstStrike == 240)
            boxerStayedActiveAtFourSeconds =
                boxerTiming.GetMode() == BossMode::Boxer;
        if (boxerTiming.GetMode() == BossMode::Cruise) {
            if (ticksSinceFirstStrike * kStep <
                    config.boss.boxerBehaviorDuration - kStep) {
                std::puts("FAIL: Boxer exited before original combat duration");
                return 1;
            }
            boxerCruisedAfterDuration = true;
            break;
        }
    }
    if (!startedBoxerCombat || !boxerStayedActiveAtFourSeconds ||
        !boxerCruisedAfterDuration) {
        std::puts("FAIL: Boxer did not retain original combat and Cruise timing");
        return 1;
    }
    BossCombatConfig transitionConfig = config.boss;
    transitionConfig.idleDecisionInterval = 100.0f;
    transitionConfig.idleMoveSpeed = 0.0f;
    transitionConfig.crystalSpikeInitialDelay = 100.0f;
    transitionConfig.crystalCubeInitialDelay = 100.0f;
    const Vector3 rightOfForward{0.1f, 1.7f, 0.0f};
    const Vector3 leftOfForward{-0.1f, 1.7f, 0.0f};
    BattleBoss transitionBoss(transitionConfig);
    transitionBoss.Reset({0.0f, transitionConfig.hoverHeight, 34.5f});
    transitionBoss.BeginBehavior(BossMode::Idle);
    for (int step = 0; step < 90; ++step)
        transitionBoss.Update(kStep, rightOfForward);
    const BossVisualPose needleEntryPose = transitionBoss.GetVisualPose();
    transitionBoss.BeginBehavior(BossMode::NeedleCombo);
    if (!nearAngle(transitionBoss.GetVisualPose().rootRotation.y,
            needleEntryPose.rootRotation.y) ||
        !near(transitionBoss.GetVisualPose().cones[0].translation.x,
            needleEntryPose.cones[0].translation.x)) {
        std::puts("FAIL: Needle Combo snapped when its windup began");
        return 1;
    }
    transitionBoss.Update(kStep, leftOfForward);
    const BossVisualPose firstNeedleTick = transitionBoss.GetVisualPose();
    const BossVisualPose firstNeedleDrawStart =
        transitionBoss.GetInterpolatedVisualPose(0.0f);
    const BossVisualPose firstNeedleDrawEnd =
        transitionBoss.GetInterpolatedVisualPose(1.0f);
    if (!nearAngle(firstNeedleDrawStart.rootRotation.y,
            needleEntryPose.rootRotation.y) ||
        !nearAngle(firstNeedleDrawEnd.rootRotation.y,
            firstNeedleTick.rootRotation.y) ||
        !near(firstNeedleDrawStart.cones[0].translation.x,
            needleEntryPose.cones[0].translation.x) ||
        !near(firstNeedleDrawEnd.cones[0].translation.x,
            firstNeedleTick.cones[0].translation.x)) {
        std::puts("FAIL: Needle Combo draw interpolation skipped its entrance pose");
        return 1;
    }
    for (int step = 1; step < 19; ++step)
        transitionBoss.Update(kStep, leftOfForward);
    const BossVisualPose needleMidPose = transitionBoss.GetVisualPose();
    if (std::abs(std::remainder(needleMidPose.rootRotation.y -
            needleEntryPose.rootRotation.y,
            2.0f * std::numbers::pi_v<float>)) > 0.02f ||
        needleMidPose.cones[0].rootTranslation.z <=
            needleEntryPose.cones[0].rootTranslation.z) {
        std::puts("FAIL: Needle Combo windup took the long turn or skipped its midpoint");
        return 1;
    }
    for (int step = 19; step < 39; ++step)
        transitionBoss.Update(kStep, leftOfForward);
    const float leftFacing = std::atan2(-0.1f, -34.5f) +
        std::numbers::pi_v<float>;
    if (!nearAngle(transitionBoss.GetVisualPose().rootRotation.y,
            leftFacing)) {
        std::puts("FAIL: Needle Combo windup did not reach its target facing");
        return 1;
    }
    transitionBoss.Reset({0.0f, transitionConfig.hoverHeight, 34.5f});
    transitionBoss.BeginBehavior(BossMode::Idle);
    for (int step = 0; step < 90; ++step)
        transitionBoss.Update(kStep, rightOfForward);
    transitionBoss.BeginBehavior(BossMode::Charge);
    transitionBoss.Update(kStep, leftOfForward);
    const float barrageYawBefore =
        transitionBoss.GetVisualPose().rootRotation.y;
    transitionBoss.BeginBehavior(BossMode::FullBarrage);
    if (!nearAngle(transitionBoss.GetVisualPose().rootRotation.y,
            barrageYawBefore)) {
        std::puts("FAIL: Full Barrage snapped its facing on entry");
        return 1;
    }
    for (int step = 0; step < 19; ++step)
        transitionBoss.Update(kStep, leftOfForward);
    if (std::abs(std::remainder(
            transitionBoss.GetVisualPose().rootRotation.y -
                barrageYawBefore,
            2.0f * std::numbers::pi_v<float>)) > 0.02f) {
        std::puts("FAIL: Full Barrage entrance took the long turn");
        return 1;
    }
    BattleBoss interruptedNeedle(transitionConfig);
    interruptedNeedle.Reset({0.0f, transitionConfig.hoverHeight, 34.5f});
    interruptedNeedle.BeginBehavior(BossMode::Idle);
    for (int step = 0; step < 90; ++step)
        interruptedNeedle.Update(kStep, rightOfForward);
    interruptedNeedle.BeginBehavior(BossMode::NeedleCombo);
    for (int step = 0; step < 20; ++step)
        interruptedNeedle.Update(kStep, leftOfForward);
    const BossVisualPose interruptedPose = interruptedNeedle.GetVisualPose();
    interruptedNeedle.BeginBehavior(BossMode::FullBarrage);
    const BossVisualPose interruptedBarrage = interruptedNeedle.GetVisualPose();
    if (!nearAngle(interruptedBarrage.rootRotation.y,
            interruptedPose.rootRotation.y) ||
        !near(interruptedBarrage.cones[0].rootTranslation.z,
            interruptedPose.cones[0].rootTranslation.z) ||
        !nearAngle(interruptedBarrage.cones[0].rotation.y,
            interruptedPose.cones[0].rotation.y)) {
        std::puts("FAIL: Full Barrage interrupted Needle Combo with a pose snap");
        return 1;
    }
    const auto poseAfterTwentyTicks = [&](BossMode mode, int renderFps) {
        BattleBoss sample(transitionConfig);
        sample.Reset({0.0f, transitionConfig.hoverHeight, 34.5f});
        sample.BeginBehavior(BossMode::Idle);
        for (int step = 0; step < 90; ++step)
            sample.Update(kStep, rightOfForward);
        sample.BeginBehavior(mode);
        double accumulator = 0.0;
        int ticks = 0;
        while (ticks < 20) {
            accumulator += 1.0 / renderFps;
            while (accumulator + 0.00000001 >= 1.0 / 60.0 &&
                    ticks < 20) {
                sample.Update(kStep, leftOfForward);
                accumulator -= 1.0 / 60.0;
                ++ticks;
            }
        }
        return sample.GetVisualPose();
    };
    for (BossMode mode : {BossMode::NeedleCombo,
            BossMode::FullBarrage}) {
        const BossVisualPose reference = poseAfterTwentyTicks(mode, 60);
        for (int fps : {30, 120}) {
            const BossVisualPose compared = poseAfterTwentyTicks(mode, fps);
            if (!nearAngle(compared.rootRotation.x,
                    reference.rootRotation.x) ||
                !nearAngle(compared.rootRotation.y,
                    reference.rootRotation.y) ||
                !near(compared.cones[0].rootTranslation.z,
                    reference.cones[0].rootTranslation.z) ||
                !nearAngle(compared.cones[0].rotation.y,
                    reference.cones[0].rotation.y)) {
                std::puts("FAIL: Boss action pose changed with render FPS");
                return 1;
            }
        }
    }
    boss.Reset({0.0f, config.boss.hoverHeight, 34.5f});
    boss.BeginBehavior(BossMode::NeedleCombo);
    const BossVisualPose needleWindupEntry = boss.GetVisualPose();
    const int needlePullbackTicks = static_cast<int>(std::round(
        config.boss.needleWindupDuration / kStep));
    const int needleWindupTicks = 3 * needlePullbackTicks;
    for (int step = 0; step < needleWindupTicks - 1; ++step) {
        boss.Update(kStep, player);
        if (step == 0 || step % needlePullbackTicks == needlePullbackTicks / 2 ||
            step % needlePullbackTicks == needlePullbackTicks - 2) {
            const BossVisualPose pose = boss.GetVisualPose();
            for (std::size_t index = 0; index < 3; ++index) {
                const float progress = std::clamp((step + 1) * kStep /
                    config.boss.needleWindupDuration - static_cast<float>(index),
                    0.0f, 1.0f);
                const Vector3 finalRoot{index == 0 ? 2.10f :
                        index == 1 ? -2.10f : 0.0f,
                    index == 2 ? -2.10f : 1.20f,
                    2.50f + config.boss.needlePullbackDistance};
                const Vector3& start =
                    needleWindupEntry.cones[index].rootTranslation;
                const Vector3& current =
                    pose.cones[index].rootTranslation;
                if (std::abs(pose.needleCharge[index] - progress) > 0.005f ||
                    boss.GetSpecialReleaseElapsed() ||
                    std::abs(current.x -
                        (start.x + (finalRoot.x - start.x) * progress)) >
                        0.005f ||
                    std::abs(current.y -
                        (start.y + (finalRoot.y - start.y) * progress)) >
                        0.005f ||
                    std::abs(current.z -
                        (start.z + (finalRoot.z - start.z) * progress)) >
                        0.005f) {
                    std::puts("FAIL: Needle Combo entrance did not blend into pullback");
                    return 1;
                }
            }
        }
    }
    BattleBoss trackingWindup(config.boss);
    BattleBoss stationaryWindup(config.boss);
    const Vector3 windupPosition{0.0f, config.boss.hoverHeight, 15.0f};
    trackingWindup.Reset(windupPosition);
    stationaryWindup.Reset(windupPosition);
    trackingWindup.BeginBehavior(BossMode::NeedleCombo);
    stationaryWindup.BeginBehavior(BossMode::NeedleCombo);
    const float maximumWindupTurn = config.boss.chargeAimTurnSpeed * kStep;
    constexpr float fullTurn = 2.0f * std::numbers::pi_v<float>;
    bool releasedAfterWindup = false;
    for (int step = 0; step <= needleWindupTicks + 1; ++step) {
        const float targetYaw = step < needlePullbackTicks ? 3.0f :
            step < 2 * needlePullbackTicks ? -3.0f :
            step < needleWindupTicks - 2 ? -0.6f : 0.8f;
        const bool overlapping = step == needlePullbackTicks + 12;
        const Vector3 movingPlayer = overlapping
            ? Vector3{windupPosition.x, player.y, windupPosition.z}
            : Vector3{windupPosition.x - 12.0f * std::sin(targetYaw),
                player.y, windupPosition.z - 12.0f * std::cos(targetYaw)};
        const float previousYaw = trackingWindup.GetVisualPose().rootRotation.y;
        const auto attacks = trackingWindup.Update(kStep, movingPlayer);
        stationaryWindup.Update(kStep, {0.0f, player.y, 3.0f});
        const bool released = trackingWindup.GetSpecialReleaseElapsed().has_value();
        if (released != stationaryWindup.GetSpecialReleaseElapsed().has_value()) {
            std::puts("FAIL: tracking during Needle Combo windup changed the release tick");
            return 1;
        }
        const BossVisualPose trackingPose = trackingWindup.GetVisualPose();
        if (released) {
            const Vector3& dash = trackingWindup.GetNeedleComboDirection();
            if (!trackingWindup.DidBeginNeedleDashThisStep() ||
                !near(dash.x, -std::sin(targetYaw)) ||
                !near(dash.z, -std::cos(targetYaw)) ||
                !nearAngle(trackingPose.rootRotation.y, targetYaw)) {
                std::puts("FAIL: Needle Combo dash did not take over from windup tracking");
                return 1;
            }
            releasedAfterWindup = true;
            break;
        }
        const float turn = overlapping ? 0.0f : std::clamp(
            std::remainder(targetYaw - previousYaw, fullTurn),
            -maximumWindupTurn, maximumWindupTurn);
        if (!nearAngle(trackingPose.rootRotation.y, previousYaw + turn) ||
            !nearAngle(trackingWindup.GetInterpolatedVisualPose(0.5f).rootRotation.y,
                previousYaw + turn * 0.5f) ||
            trackingWindup.DidBeginNeedleDashThisStep() || !attacks.empty()) {
            std::puts("FAIL: Needle Combo windup facing did not track by the shortest turn");
            return 1;
        }
        const BossVisualPose stationaryPose = stationaryWindup.GetVisualPose();
        for (std::size_t index = 0; index < trackingPose.cones.size(); ++index) {
            const Vector3& moving = trackingPose.cones[index].rootTranslation;
            const Vector3& stationary = stationaryPose.cones[index].rootTranslation;
            if (!near(moving.x, stationary.x) || !near(moving.y, stationary.y) ||
                !near(moving.z, stationary.z) || !near(trackingPose.needleCharge[index],
                    stationaryPose.needleCharge[index])) {
                std::puts("FAIL: Needle Combo windup tracking changed local pullback");
                return 1;
            }
        }
    }
    if (!releasedAfterWindup) {
        std::puts("FAIL: Needle Combo did not release after all three pullbacks");
        return 1;
    }
    BattleBoss turningNeedle(config.boss);
    turningNeedle.Reset({0.0f, config.boss.hoverHeight, 34.5f});
    turningNeedle.BeginBehavior(BossMode::NeedleCombo);
    for (int step = 0; step < needleWindupTicks; ++step)
        turningNeedle.Update(kStep, distantPlayer);
    const float initialNeedleYaw = turningNeedle.GetVisualPose().rootRotation.y;
    bool turnedWhileDashing = false;
    bool stayedAttachedWhileDashing = true;
    for (int step = 0; step < 75 &&
            !turningNeedle.DidBeginStrikeThisStep(); ++step) {
        turningNeedle.Update(kStep, {10.0f, player.y, player.z});
        if (turningNeedle.DidBeginStrikeThisStep()) break;
        const BossVisualPose pose = turningNeedle.GetVisualPose();
        turnedWhileDashing |= std::abs(std::remainder(
            pose.rootRotation.y - initialNeedleYaw,
            2.0f * std::numbers::pi_v<float>)) > 0.2f;
        for (std::size_t index = 0; index < 3; ++index) {
            const float expectedX = index == 0 ? 2.10f :
                index == 1 ? -2.10f : 0.0f;
            const float expectedY = index == 2 ? -2.10f : 1.20f;
            const Vector3& local = pose.cones[index].rootTranslation;
            stayedAttachedWhileDashing &=
                std::abs(local.x - expectedX) < 0.002f &&
                std::abs(local.y - expectedY) < 0.002f &&
                std::abs(local.z - (2.50f +
                    config.boss.needlePullbackDistance)) < 0.002f;
        }
    }
    if (!turnedWhileDashing || !stayedAttachedWhileDashing ||
        !turningNeedle.DidBeginStrikeThisStep()) {
        std::puts("FAIL: Needle Combo did not carry all three cones through a turning dash");
        return 1;
    }
    BattleBoss lockedNeedle(config.boss);
    lockedNeedle.Reset({0.0f, config.boss.hoverHeight, 34.5f});
    lockedNeedle.BeginBehavior(BossMode::NeedleCombo);
    const Vector3 originalNeedleTarget{0.0f, player.y, 0.0f};
    bool reachedLockDistance = false;
    float fastestNeedleStep = 0.0f;
    for (int step = 0; step < needleWindupTicks + 120; ++step) {
        const float previousZ = lockedNeedle.GetPosition().z;
        lockedNeedle.Update(kStep, originalNeedleTarget);
        fastestNeedleStep = std::max(fastestNeedleStep,
            previousZ - lockedNeedle.GetPosition().z);
        if (lockedNeedle.GetPosition().z <=
                config.boss.needleTrackingLockDistance + 0.001f) {
            reachedLockDistance = true;
            break;
        }
    }
    if (!reachedLockDistance || lockedNeedle.DidBeginStrikeThisStep() ||
        fastestNeedleStep <= config.boss.boxerEntryDashSpeed * kStep ||
        fastestNeedleStep > config.boss.needleDashSpeed * kStep + 0.001f) {
        std::puts("FAIL: Needle Combo did not lock its dash before striking");
        return 1;
    }
    const float lockedNeedleX = lockedNeedle.GetPosition().x;
    const Vector3 lockedNeedleDirection =
        lockedNeedle.GetNeedleComboDirection();
    bool lockedNeedleStruck = false;
    int lockedDashTicks = 0;
    for (int step = 0; step < 60; ++step) {
        lockedNeedle.Update(kStep, {10.0f, player.y, 0.0f});
        ++lockedDashTicks;
        if (std::abs(lockedNeedle.GetPosition().x - lockedNeedleX) > 0.001f) {
            std::puts("FAIL: Needle Combo resumed tracking after locking its dash");
            return 1;
        }
        const Vector3& direction = lockedNeedle.GetNeedleComboDirection();
        if (std::hypot(direction.x - lockedNeedleDirection.x,
                direction.z - lockedNeedleDirection.z) > 0.001f) {
            std::puts("FAIL: Needle Combo finisher direction changed after dash lock");
            return 1;
        }
        if (lockedNeedle.DidBeginStrikeThisStep()) {
            lockedNeedleStruck = true;
            break;
        }
    }
    const int expectedLockedDashTicks = static_cast<int>(std::ceil(
        (config.boss.needleTrackingLockDistance -
            config.boss.needleFrontDistance) /
        (config.boss.needleDashSpeed * kStep)));
    if (!lockedNeedleStruck ||
        std::abs(lockedDashTicks - expectedLockedDashTicks) > 1 ||
        std::abs(lockedNeedle.GetPosition().z -
            config.boss.needleFrontDistance) > 0.02f) {
        std::puts("FAIL: Needle Combo did not finish its locked dash before striking");
        return 1;
    }
    lockedNeedle.Reset({0.0f, config.boss.hoverHeight, 34.5f});
    lockedNeedle.BeginBehavior(BossMode::NeedleCombo);
    for (int step = 0; step < needleWindupTicks + 2; ++step)
        lockedNeedle.Update(kStep, {10.0f, player.y, 0.0f});
    if (lockedNeedle.GetPosition().x < 0.1f) {
        std::puts("FAIL: Needle Combo reset retained its old locked direction");
        return 1;
    }
    turningNeedle.ApplyKnockback(
        {turningNeedle.GetPosition().x - 1.0f,
            turningNeedle.GetPosition().y,
            turningNeedle.GetPosition().z}, 2.0f);
    turningNeedle.Update(kStep, {10.0f, player.y, player.z});
    for (float alpha : {0.0f, 0.5f, 1.0f}) {
        const BossVisualPose pose = turningNeedle.GetInterpolatedVisualPose(alpha);
        for (std::size_t index = 1; index < 3; ++index) {
            const Vector3& local = pose.cones[index].rootTranslation;
            const float expectedX = index == 1 ? -2.10f : 0.0f;
            const float expectedY = index == 1 ? 1.20f : -2.10f;
            if (std::abs(local.x - expectedX) > 0.002f ||
                std::abs(local.y - expectedY) > 0.002f ||
                std::abs(local.z - (2.50f +
                    config.boss.needlePullbackDistance)) > 0.002f) {
                std::puts("FAIL: unspent needles detached during knockback or rendering interpolation");
                return 1;
            }
        }
    }
    turningNeedle.Reset({0.0f, config.boss.hoverHeight, 34.5f});
    if (turningNeedle.GetMode() != BossMode::Entrance ||
        std::abs(turningNeedle.GetInterpolatedVisualPose(0.0f)
            .cones[0].rootTranslation.x) > 0.001f) {
        std::puts("FAIL: Needle Combo reset retained an old needle pose");
        return 1;
    }
    bool needleHit = false;
    std::uint64_t needleIds[3]{};
    int needleIdCount = 0;
    std::array<bool, 3> needlePartMoved{};
    bool needleReachedPlayer = false;
    bool needleImpact = false;
    bool needleImpactStartedAfterStrike = true;
    bool needleImpactMatchedTarget = true;
    bool needleImpactMatchedFacing = true;
    bool needleTipMatchedPose = true;
    bool needleSweepStayedContinuous = true;
    std::array<bool, 3> needleTintFadedOnStrike{};
    bool needleTintPreservedStrikeOrder = true;
    int needleCueCount = 0;
    Vector3 previousStrikeTip{};
    std::uint64_t previousStrikeId = 0;
    bool snappedToChargeForm = false;
    bool heldChargeFormUntilIdle = true;
    bool beganNormalIdleBlend = false;
    bool enteredChargeForm = false;
    int chargeFormTicks = 0;
    for (int step = 0; step < 400 &&
            boss.GetMode() == BossMode::NeedleCombo; ++step) {
        const BossVisualPose previousPose = boss.GetVisualPose();
        const auto events = boss.Update(kStep, player);
        needleCueCount += boss.DidBeginStrikeThisStep() ? 1 : 0;
        const BossVisualPose currentPose = boss.GetVisualPose();
        const bool enteredImpact = HasAttack(events,
            BossAttackType::NeedleImpact);
        if (!enteredChargeForm && needleIdCount == 3 &&
            boss.GetNeedlePose() == BossNeedlePose::ChargeForm) {
            enteredChargeForm = true;
            const BossVisualPose drawStart =
                boss.GetInterpolatedVisualPose(0.0f);
            snappedToChargeForm =
                std::abs(currentPose.cones[2].rootTranslation.z) < 0.002f &&
                std::abs(currentPose.coreRotation.x -
                    std::numbers::pi_v<float> * 0.5f) < 0.002f &&
                std::abs(drawStart.cones[2].rootTranslation.z) < 0.002f &&
                std::abs(drawStart.coreRotation.x -
                    std::numbers::pi_v<float> * 0.5f) < 0.002f;
        }
        if (enteredChargeForm && boss.GetMode() == BossMode::NeedleCombo) {
            ++chargeFormTicks;
            heldChargeFormUntilIdle &=
                boss.GetNeedlePose() == BossNeedlePose::ChargeForm &&
                std::abs(currentPose.cones[2].rootTranslation.z) < 0.002f &&
                std::abs(currentPose.coreRotation.x -
                    std::numbers::pi_v<float> * 0.5f) < 0.002f;
        }
        if (enteredChargeForm && boss.GetMode() == BossMode::Idle) {
            const float idleRotation = currentPose.cones[0].rotation.x;
            beganNormalIdleBlend =
                boss.GetNeedlePose() == BossNeedlePose::Spread &&
                idleRotation > 0.001f && idleRotation < 0.30f;
        }
        if (enteredImpact && !needleImpact) {
            const Vector3 expectedImpact{boss.GetPosition().x,
                boss.GetPosition().y,
                boss.GetPosition().z - config.boss.needleStrikeOffset};
            for (const BossAttackEvent& event : events) {
                if (event.type != BossAttackType::NeedleImpact) {
                    continue;
                }
                needleImpactStartedAfterStrike &=
                    !HasAttack(events, BossAttackType::NeedleStrike) &&
                    std::hypot(event.previousPosition.x -
                            previousStrikeTip.x,
                        event.previousPosition.y - previousStrikeTip.y,
                        event.previousPosition.z - previousStrikeTip.z) <
                        0.002f;
                needleImpactMatchedTarget &=
                    std::hypot(event.position.x - expectedImpact.x,
                        event.position.y - expectedImpact.y,
                        event.position.z - expectedImpact.z) < 0.002f;
                const Vector3& direction = boss.GetNeedleComboDirection();
                needleImpactMatchedFacing &=
                    std::abs(direction.x) < 0.001f &&
                    std::abs(direction.z + 1.0f) < 0.001f;
            }
        }
        for (const BossAttackEvent& event : events) {
            needleImpact |= event.type == BossAttackType::NeedleImpact;
            if (event.type == BossAttackType::NeedleStrike) {
                needleHit = true;
                if (Collision::SweepSphereAgainstMovingSphere(
                        event.previousPosition, event.position, event.radius,
                        {player.x, 3.5f, player.z},
                        {player.x, 3.5f, player.z},
                        FirstPersonTuning::kPlayerColliderRadius).didHit) {
                    boss.RegisterNeedleStrikeHit(event.attackId);
                }
                needleReachedPlayer |= std::hypot(boss.GetPosition().x -
                    player.x, boss.GetPosition().z - player.z) < 5.1f;
                if (needleIdCount == 0 ||
                    event.attackId != needleIds[needleIdCount - 1]) {
                    if (needleIdCount < 3) {
                        needleIds[needleIdCount++] = event.attackId;
                    }
                }
                if (needleIdCount >= 1 && needleIdCount <= 3) {
                    const std::size_t index = static_cast<std::size_t>(
                        needleIdCount - 1);
                    const Vector3& local =
                        currentPose.cones[index].rootTranslation;
                    const float sine = std::sin(currentPose.rootRotation.y);
                    const float cosine = std::cos(currentPose.rootRotation.y);
                    const Vector3 worldRoot{
                        boss.GetPosition().x + local.x * cosine +
                            local.z * sine,
                        boss.GetPosition().y + local.y,
                        boss.GetPosition().z - local.x * sine +
                            local.z * cosine};
                    const Vector3& angle = currentPose.cones[index].rotation;
                    const float offset = config.boss.needleComboTipOffset;
                    const float localX = -offset * std::cos(angle.x) *
                        std::sin(angle.y);
                    const float localY = offset * std::sin(angle.x);
                    const float localZ = -offset * std::cos(angle.x) *
                        std::cos(angle.y);
                    const Vector3 expectedTip{
                        worldRoot.x + localX * cosine + localZ * sine,
                        worldRoot.y + localY,
                        worldRoot.z - localX * sine + localZ * cosine};
                    const float tipDifference =
                        std::hypot(event.position.x - expectedTip.x,
                            event.position.y - expectedTip.y,
                            event.position.z - expectedTip.z);
                    if (!enteredImpact) {
                        needleTipMatchedPose &= tipDifference < 0.002f;
                        needleTintFadedOnStrike[index] |=
                            currentPose.needleCharge[index] <
                                previousPose.needleCharge[index];
                        for (std::size_t cone = 0; cone < 3; ++cone) {
                            if (cone != index) {
                                const float expectedTint = cone > index ? 1.0f : 0.0f;
                                needleTintPreservedStrikeOrder &= std::abs(
                                    currentPose.needleCharge[cone] - expectedTint) <
                                    0.001f;
                            }
                        }
                    }
                    needleSweepStayedContinuous &= std::hypot(
                        event.position.x - event.previousPosition.x,
                        event.position.y - event.previousPosition.y,
                        event.position.z - event.previousPosition.z) < 1.5f;
                    if (previousStrikeId == event.attackId) {
                        needleSweepStayedContinuous &=
                            std::hypot(event.previousPosition.x -
                                    previousStrikeTip.x,
                                event.previousPosition.y -
                                    previousStrikeTip.y,
                                event.previousPosition.z -
                                    previousStrikeTip.z) < 0.002f;
                    }
                    previousStrikeTip = event.position;
                    previousStrikeId = event.attackId;
                    const Vector3& before =
                        previousPose.cones[index].rootTranslation;
                    const Vector3& after =
                        currentPose.cones[index].rootTranslation;
                    needlePartMoved[index] |= std::abs(after.x - before.x) >
                            0.05f || std::abs(after.y - before.y) > 0.05f ||
                        std::abs(after.z - before.z) > 0.05f;
                }
            }
        }
    }
    if (!needleHit || !needleReachedPlayer || !needleImpact ||
        !snappedToChargeForm || !heldChargeFormUntilIdle ||
        !beganNormalIdleBlend || chargeFormTicks < 120 ||
        boss.GetMode() != BossMode::Idle ||
        std::abs(boss.GetVisualPose().cones[2].rootTranslation.z) > 0.001f ||
        !needleImpactStartedAfterStrike || !needleImpactMatchedTarget ||
        !needleImpactMatchedFacing ||
        !needleTipMatchedPose || !needleSweepStayedContinuous ||
        needleIdCount != 3 || needleCueCount != 3 ||
        !std::all_of(needlePartMoved.begin(),
            needlePartMoved.end(), [](bool moved) { return moved; }) ||
        needleIds[0] == needleIds[1] || needleIds[1] == needleIds[2]) {
        std::printf("FAIL: Needle Combo windows hit=%d reached=%d impact=%d snap=%d held=%d blend=%d holdTicks=%d idle=%d impactOrder=%d impactTarget=%d pose=%d sweep=%d ids=%d parts=%d%d%d\n",
            needleHit, needleReachedPlayer, needleImpact,
            snappedToChargeForm, heldChargeFormUntilIdle,
            beganNormalIdleBlend, chargeFormTicks,
            boss.GetMode() == BossMode::Idle,
            needleImpactStartedAfterStrike, needleImpactMatchedTarget,
            needleTipMatchedPose, needleSweepStayedContinuous,
            needleIdCount, needlePartMoved[0], needlePartMoved[1],
            needlePartMoved[2]);
        return 1;
    }
    if (!needleTintPreservedStrikeOrder ||
        !std::all_of(needleTintFadedOnStrike.begin(),
            needleTintFadedOnStrike.end(), [](bool faded) { return faded; })) {
        std::puts("FAIL: Needle Combo tint did not fade in strike order");
        return 1;
    }
    BattleBoss missedNeedle(config.boss);
    missedNeedle.Reset({0.0f, config.boss.hoverHeight, 34.5f});
    missedNeedle.BeginBehavior(BossMode::NeedleCombo);
    int missedNeedleStrikes = 0;
    for (int step = 0; step < needleWindupTicks + 180; ++step) {
        for (const BossAttackEvent& event : missedNeedle.Update(kStep,
                player)) {
            missedNeedleStrikes += event.type ==
                BossAttackType::NeedleStrike;
        }
        if (missedNeedle.GetMode() == BossMode::Boxer) {
            break;
        }
    }
    if (missedNeedle.GetMode() != BossMode::Boxer ||
        missedNeedleStrikes == 0) {
        std::puts("FAIL: missed first Needle strike did not switch to Boxer");
        return 1;
    }
    if (std::abs(missedNeedle.GetVisualPose()
            .cones[0].rootTranslation.z) > 0.001f ||
        std::abs(missedNeedle.GetInterpolatedVisualPose(0.0f)
            .cones[0].rootTranslation.z) > 0.001f) {
        std::puts("FAIL: canceled Needle Combo left a detached cone in the render pose");
        return 1;
    }
    BattleBoss closeNeedle(config.boss);
    closeNeedle.Reset({player.x, config.boss.hoverHeight, player.z});
    closeNeedle.BeginBehavior(BossMode::NeedleCombo);
    bool closeStrike = false;
    for (int step = 0; step < needleWindupTicks + 4 && !closeStrike; ++step) {
        const auto attacks = closeNeedle.Update(kStep, player);
        if (closeNeedle.DidBeginNeedleDashThisStep()) {
            std::puts("FAIL: a Needle Combo already in reach emitted a dash cue");
            return 1;
        }
        closeStrike = HasAttack(attacks, BossAttackType::NeedleStrike);
    }
    if (!closeStrike) {
        std::puts("FAIL: close Needle Combo did not strike after its windup");
        return 1;
    }
    const BossVisualPose barrageEntryPose = boss.GetVisualPose();
    boss.BeginBehavior(BossMode::FullBarrage);
    const BossVisualPose barrageStartPose = boss.GetVisualPose();
    if (!nearAngle(barrageStartPose.rootRotation.y,
            barrageEntryPose.rootRotation.y) ||
        !nearAngle(barrageStartPose.rootRotation.x,
            barrageEntryPose.rootRotation.x) ||
        !near(barrageStartPose.cones[0].translation.x,
            barrageEntryPose.cones[0].translation.x)) {
        std::puts("FAIL: Full Barrage snapped when its entrance began");
        return 1;
    }
    int crystalShots = 0;
    bool turnedUpBeforeAscent = false;
    bool turnedDownBeforeFiring = false;
    bool spreadBeforeFiring = false;
    bool firedAboveDeployment = false;
    bool chargeFormAfterFiring = false;
    bool barrageEntranceMidpoint = false;
    bool barrageEntranceEnd = false;
    bool barrageExitMidpoint = false;
    bool barrageExitEnd = false;
    bool barrageExitStarted = false;
    int barrageExitTicks = 0;
    float barrageExitStartCore = 0.0f;
    for (int step = 0; step < 600; ++step) {
        for (const BossAttackEvent& event : boss.Update(kStep, player)) {
            if (event.type == BossAttackType::CrystalSpike ||
                event.type == BossAttackType::CrystalCube) {
                ++crystalShots;
                firedAboveDeployment |= boss.GetPosition().y >
                    config.boss.hoverHeight + 0.01f;
            }
        }
        const BossVisualPose pose = boss.GetVisualPose();
        if (step == 18) {
            const float progress = (step + 1) * kStep /
                config.boss.barrageTurnUpDuration;
            barrageEntranceMidpoint = std::abs(pose.rootRotation.x -
                    std::numbers::pi_v<float> * 0.5f * progress) <
                    0.005f &&
                std::abs(pose.cones[0].translation.x -
                    (barrageEntryPose.cones[0].translation.x +
                        (1.0f - barrageEntryPose.cones[0].translation.x) *
                        progress)) < 0.005f;
        }
        if (step == 38) {
            barrageEntranceEnd =
                std::abs(pose.rootRotation.x -
                    std::numbers::pi_v<float> * 0.5f) < 0.005f &&
                std::abs(pose.cones[0].translation.x - 1.0f) < 0.005f;
        }
        if (!barrageExitStarted &&
            boss.GetMode() == BossMode::FullBarrage &&
            boss.GetNeedlePose() == BossNeedlePose::ChargeForm &&
            crystalShots == 10) {
            barrageExitStarted = true;
            barrageExitStartCore = pose.coreRotation.x;
        } else if (barrageExitStarted &&
            boss.GetMode() == BossMode::FullBarrage) {
            ++barrageExitTicks;
            if (barrageExitTicks == 16) {
                const float progress = barrageExitTicks * kStep /
                    config.boss.barrageChargeTransitionDuration;
                barrageExitMidpoint = std::abs(pose.coreRotation.x -
                    (barrageExitStartCore +
                        (std::numbers::pi_v<float> * 0.5f -
                            barrageExitStartCore) * progress)) < 0.005f;
            }
        } else if (barrageExitStarted &&
            boss.GetMode() != BossMode::FullBarrage) {
            barrageExitEnd =
                std::abs(pose.coreRotation.x -
                    std::numbers::pi_v<float> * 0.5f) < 0.005f;
        }
        turnedUpBeforeAscent |= crystalShots == 0 &&
            pose.rootRotation.x > 0.5f &&
            boss.GetPosition().y == config.boss.hoverHeight;
        turnedDownBeforeFiring |= crystalShots == 0 &&
            pose.rootRotation.x < -0.5f;
        spreadBeforeFiring |= crystalShots == 0 &&
            boss.GetNeedlePose() == BossNeedlePose::Spread;
        chargeFormAfterFiring |= crystalShots == 10 &&
            boss.GetNeedlePose() == BossNeedlePose::ChargeForm;
        if (step > 0 && boss.GetMode() != BossMode::FullBarrage) break;
    }
    const int consumedSlots = static_cast<int>(std::count_if(
        boss.GetSpikeSlots().begin(), boss.GetSpikeSlots().end(),
        [](const BossCrystalSlot& slot) { return slot.consumed; })) +
        static_cast<int>(std::count_if(boss.GetCubeSlots().begin(),
            boss.GetCubeSlots().end(),
            [](const BossCrystalSlot& slot) { return slot.consumed; }));
    if (crystalShots != 10 || consumedSlots != 10 ||
        !turnedUpBeforeAscent || !turnedDownBeforeFiring ||
        !spreadBeforeFiring || firedAboveDeployment ||
        !chargeFormAfterFiring || !barrageEntranceMidpoint ||
        !barrageEntranceEnd || !barrageExitMidpoint || !barrageExitEnd) {
        std::puts("FAIL: final barrage ascent, dive, firing and pose sequence");
        return 1;
    }
    BattleBoss aimedBarrage(config.boss);
    aimedBarrage.Reset({0.0f, config.boss.hoverHeight, config.boss.barrageDeploymentZ});
    aimedBarrage.BeginBehavior(BossMode::FullBarrage);
    const Vector3 beforeTurnPlayer{6.0f, player.y, 2.0f};
    const Vector3 firingStartPlayer{-6.0f, player.y, 2.0f};
    BattleBoss trackingBarrage = aimedBarrage;
    BattleBoss stationaryBarrage = aimedBarrage;
    int trackedShots = 0;
    bool trackedAcrossWrap = false;
    for (int step = 0; step < 600 && trackingBarrage.GetMode() == BossMode::FullBarrage; ++step) {
        const bool firing = trackingBarrage.GetSpecialReleaseElapsed().has_value() &&
            trackingBarrage.GetNeedlePose() == BossNeedlePose::Spread;
        const Vector3 trackingTarget = firing ? beforeTurnPlayer : firingStartPlayer;
        const float yawBefore = trackingBarrage.GetVisualPose().rootRotation.y;
        const auto shots = trackingBarrage.Update(kStep, trackingTarget);
        const auto stationaryShots = stationaryBarrage.Update(kStep, firingStartPlayer);
        if (!std::equal(shots.begin(), shots.end(), stationaryShots.begin(), stationaryShots.end(),
                [](const BossAttackEvent& a, const BossAttackEvent& b) {
                    return a.type == b.type &&
                        a.position.x == b.position.x && a.position.y == b.position.y &&
                        a.position.z == b.position.z && a.direction.x == b.direction.x &&
                        a.direction.y == b.direction.y && a.direction.z == b.direction.z &&
                        a.oscillationPhase == b.oscillationPhase;
                })) {
            std::puts("FAIL: Swarmfall firing aim changed the crystal timing or route");
            return 1;
        }
        trackedShots += static_cast<int>(shots.size());
        if (firing) {
            const Vector3& position = trackingBarrage.GetPosition();
            const float targetYaw = std::atan2(trackingTarget.x - position.x,
                trackingTarget.z - position.z) + std::numbers::pi_v<float>;
            const float yaw = trackingBarrage.GetVisualPose().rootRotation.y;
            const float delta = std::remainder(yaw - yawBefore,
                2.0f * std::numbers::pi_v<float>);
            const float maxTurn = config.boss.chargeAimTurnSpeed * kStep;
            const float expected = std::clamp(std::remainder(targetYaw - yawBefore,
                2.0f * std::numbers::pi_v<float>), -maxTurn, maxTurn);
            if (!near(delta, expected)) {
                std::puts("FAIL: Swarmfall did not smoothly track the player during firing");
                return 1;
            }
            trackedAcrossWrap |= delta < 0.0f &&
                std::abs(targetYaw - yawBefore) > std::numbers::pi_v<float>;
        }
    }
    if (!trackedAcrossWrap || trackedShots != 10 ||
        trackingBarrage.GetMode() != BossMode::Charge) {
        std::puts("FAIL: Swarmfall did not complete ten tracked shots and enter Charge");
        return 1;
    }
    bool reachedExit = false;
    for (int step = 0; step < 600 && !reachedExit; ++step) {
        aimedBarrage.Update(kStep, beforeTurnPlayer);
        reachedExit = aimedBarrage.GetMode() == BossMode::FullBarrage &&
            aimedBarrage.GetNeedlePose() == BossNeedlePose::ChargeForm;
    }
    const float beforeTurn = aimedBarrage.GetVisualPose().rootRotation.y;
    const Vector3 prepPlayer{-6.0f, player.y, 2.0f};
    aimedBarrage.Update(kStep, prepPlayer);
    const float firstTurn = std::remainder(
        aimedBarrage.GetVisualPose().rootRotation.y - beforeTurn,
        2.0f * std::numbers::pi_v<float>);
    if (!reachedExit || !near(firstTurn, config.boss.chargeAimTurnSpeed * kStep) ||
        !nearAngle(aimedBarrage.GetInterpolatedVisualPose(0.5f).rootRotation.y,
            beforeTurn + firstTurn * 0.5f)) {
        std::puts("FAIL: Swarmfall exit did not aim smoothly across the angle boundary");
        return 1;
    }
    for (int step = 0; step < 120 && aimedBarrage.GetMode() == BossMode::FullBarrage; ++step)
        aimedBarrage.Update(kStep, prepPlayer);
    if (aimedBarrage.GetMode() != BossMode::Charge) {
        std::puts("FAIL: Swarmfall aim test reached an unexpected followup mode");
        return 1;
    }
    const Vector3 lateDodge{23.0f, player.y, 30.0f};
    float simulatedPrepareTime = 0.0f;
    int prepareTicks = 0;
    while (simulatedPrepareTime < config.boss.chargePrepareDuration && prepareTicks < 120) {
        ++prepareTicks;
        simulatedPrepareTime += kStep;
        const bool launchTick = simulatedPrepareTime >= config.boss.chargePrepareDuration;
        const float previousYaw = aimedBarrage.GetVisualPose().rootRotation.y;
        const Vector3 previousPosition = aimedBarrage.GetPosition();
        aimedBarrage.Update(kStep, launchTick ? lateDodge : prepPlayer);
        const float yaw = aimedBarrage.GetVisualPose().rootRotation.y;
        const Vector3& position = aimedBarrage.GetPosition();
        const bool pullingBack = simulatedPrepareTime > config.boss.chargeTurnDuration &&
            simulatedPrepareTime <= config.boss.chargeTurnDuration +
                config.boss.chargePullbackDuration;
        const float pullbackStep = config.boss.chargePullbackDistance * kStep /
            config.boss.chargePullbackDuration;
        if (aimedBarrage.DidBeginChargeThisStep() != launchTick ||
            std::abs(std::remainder(yaw - previousYaw,
                2.0f * std::numbers::pi_v<float>)) >
                config.boss.chargeAimTurnSpeed * kStep + 0.001f ||
            (pullingBack && (!near(position.x - previousPosition.x,
                std::sin(yaw) * pullbackStep) ||
                !near(position.z - previousPosition.z, std::cos(yaw) * pullbackStep)))) {
            std::puts("FAIL: Swarmfall Charge changed timing or left its visible aim axis");
            return 1;
        }
    }
    const float lockedYaw = aimedBarrage.GetVisualPose().rootRotation.y;
    const Vector3 lockedDirection = aimedBarrage.GetChargeDirection();
    const Vector3 dashStart = aimedBarrage.GetPosition();
    const auto dashEvents = aimedBarrage.Update(kStep, lateDodge);
    const auto tip = std::find_if(dashEvents.begin(), dashEvents.end(),
        [](const BossAttackEvent& event) { return event.type == BossAttackType::ChargeImpact; });
    const Vector3& dashPosition = aimedBarrage.GetPosition();
    if (!near(lockedDirection.x, -std::sin(lockedYaw)) ||
        !near(lockedDirection.z, -std::cos(lockedYaw)) ||
        !nearAngle(aimedBarrage.GetVisualPose().rootRotation.y, lockedYaw) ||
        !near(dashPosition.x, dashStart.x + lockedDirection.x * config.boss.chargeSpeed * kStep) ||
        !near(dashPosition.z, dashStart.z + lockedDirection.z * config.boss.chargeSpeed * kStep) ||
        tip == dashEvents.end() ||
        !near(tip->position.x, dashPosition.x + lockedDirection.x * config.boss.chargeTipOffset) ||
        !near(tip->position.z, dashPosition.z + lockedDirection.z * config.boss.chargeTipOffset)) {
        std::puts("FAIL: Swarmfall dash and tip did not lock to the displayed yaw");
        return 1;
    }
    const auto verifyCrystalExit = [&](bool spike) {
        BossCombatConfig crystalConfig = config.boss;
        crystalConfig.idleDecisionInterval = 100.0f;
        crystalConfig.idleMoveSpeed = 0.0f;
        crystalConfig.crystalSpikeInitialDelay = spike ? 0.05f : 100.0f;
        crystalConfig.crystalCubeInitialDelay = spike ? 100.0f : 0.05f;
        crystalConfig.crystalSpikeInterval = 100.0f;
        crystalConfig.crystalCubeInterval = 100.0f;
        BattleBoss crystalBoss(crystalConfig);
        crystalBoss.Reset({0.0f, crystalConfig.hoverHeight, 20.0f});
        crystalBoss.BeginBehavior(BossMode::Idle);
        bool sawRise = false;
        for (int step = 0; step < 120; ++step) {
            const auto events = crystalBoss.Update(kStep, distantPlayer);
            const BossCrystalSlot& slot = spike
                ? crystalBoss.GetSpikeSlots()[0]
                : crystalBoss.GetCubeSlots()[0];
            const BossVisualPose pose = crystalBoss.GetVisualPose();
            const float angle = pose.crystalAngle +
                (spike ? 0.0f : std::numbers::pi_v<float> * 0.25f);
            const float baseY = crystalBoss.GetPosition().y +
                std::sin(angle) * crystalConfig.crystalHaloRadius *
                    (spike ? 1.0f : 0.76f);
            const BossAttackType type = spike
                ? BossAttackType::CrystalSpike : BossAttackType::CrystalCube;
            if (slot.launchTime > 0.0f) {
                const float expectedY = std::min(
                    crystalConfig.crystalExitWorldY,
                    baseY + crystalConfig.crystalLaunchSpeed *
                        slot.launchTime);
                if (HasAttack(events, type) ||
                    std::abs(slot.position.y - expectedY) > 0.001f ||
                    std::abs((spike ? pose.spikes[0] : pose.cubes[0])
                        .translation.y -
                        (expectedY - crystalBoss.GetPosition().y)) >
                        0.001f) return false;
                sawRise |= slot.launchTime > 0.4f;
            }
            if (HasAttack(events, type)) {
                return sawRise && step > 35 && step < 75 &&
                    slot.launchTime == 0.0f &&
                    std::abs(slot.position.y -
                        crystalConfig.crystalExitWorldY) < 0.001f;
            }
        }
        return false;
    };
    if (!verifyCrystalExit(true) || !verifyCrystalExit(false)) {
        std::puts("FAIL: Spike/Cube did not rise at speed 35 and fire at world Y=35");
        return 1;
    }
    BattleBoss closeBarrage(config.boss);
    closeBarrage.Reset({0.0f, config.boss.hoverHeight,
        config.boss.barrageDeploymentZ});
    closeBarrage.BeginBehavior(BossMode::FullBarrage);
    for (int step = 0; step < 600 &&
            closeBarrage.GetMode() == BossMode::FullBarrage; ++step) {
        closeBarrage.Update(kStep,
            {0.0f, 1.7f, config.boss.barrageDeploymentZ});
    }
    if (closeBarrage.GetMode() != BossMode::Cruise) {
        std::puts("FAIL: final barrage did not avoid close-range charge");
        return 1;
    }
    const auto cruiseRingStart = closeBarrage.GetBarrageRing();
    for (int step = 0; step < 10; ++step) {
        closeBarrage.Update(kStep,
            {0.0f, 1.7f, config.boss.barrageDeploymentZ});
    }
    const auto cruiseRingFading = closeBarrage.GetBarrageRing();
    for (int step = 0; step < 15; ++step) {
        closeBarrage.Update(kStep,
            {0.0f, 1.7f, config.boss.barrageDeploymentZ});
    }
    if (!cruiseRingStart || !cruiseRingFading ||
        std::abs(cruiseRingStart->radius - cruiseRingFading->radius) > 0.001f ||
        cruiseRingFading->opacity >= cruiseRingStart->opacity ||
        closeBarrage.GetBarrageRing()) {
        std::puts("FAIL: close-range barrage ring did not fade without expanding");
        return 1;
    }
    BattleBoss travelingBarrage(config.boss);
    travelingBarrage.Reset({10.0f, config.boss.hoverHeight, 20.0f});
    travelingBarrage.BeginBehavior(BossMode::FullBarrage);
    bool facedDeploymentTravel = false;
    for (int step = 0; step < 180 && !facedDeploymentTravel; ++step) {
        const Vector3 before = travelingBarrage.GetPosition();
        travelingBarrage.Update(kStep, player);
        if (travelingBarrage.GetPosition().x < before.x - 0.001f) {
            const float expectedYaw = std::atan2(-before.x,
                config.boss.barrageDeploymentZ - before.z) +
                3.141592654f;
            facedDeploymentTravel = std::abs(std::remainder(
                travelingBarrage.GetVisualPose().rootRotation.y - expectedYaw,
                6.283185307f)) < 0.001f;
        }
    }
    if (!facedDeploymentTravel) {
        std::puts("FAIL: final barrage did not face deployment travel");
        return 1;
    }
    BossCombatConfig slotConfig = config.boss;
    slotConfig.idleDecisionInterval = 100.0f;
    slotConfig.crystalSpikeInitialDelay = 0.05f;
    slotConfig.crystalSpikeInterval = 100.0f;
    slotConfig.crystalCubeInitialDelay = 100.0f;
    BattleBoss slotBoss(slotConfig);
    slotBoss.Reset({0.0f, slotConfig.hoverHeight, 20.0f});
    slotBoss.BeginBehavior(BossMode::Idle);
    bool slotLaunched = false;
    bool slotFired = false;
    bool slotReloaded = false;
    bool slotPreservedDuringCruise = false;
    bool remoteSpikeShot = false;
    bool cruiseFacedTravel = false;
    int crystalStartCues = 0;
    for (int step = 0; step < 240; ++step) {
        const auto events = slotBoss.Update(kStep, {0.0f, 1.7f, 0.0f});
        const Vector3 travel{
            slotBoss.GetPosition().x - slotBoss.GetPreviousPosition().x,
            0.0f,
            slotBoss.GetPosition().z - slotBoss.GetPreviousPosition().z};
        if (slotBoss.GetMode() == BossMode::Cruise &&
            std::hypot(travel.x, travel.z) > 0.001f) {
            cruiseFacedTravel |= nearAngle(
                slotBoss.GetVisualPose().rootRotation.y,
                std::atan2(travel.x, travel.z) +
                    std::numbers::pi_v<float>);
        }
        for (const BossAttackEvent& event : events) {
            if (event.type != BossAttackType::CrystalSpike) continue;
            const float toWallX = -event.position.x;
            const float toWallZ = -16.0f - event.position.z;
            const float toWallLength = std::hypot(toWallX, toWallZ);
            remoteSpikeShot = near(event.position.x,
                    -24.0f + slotConfig.coreRadius) &&
                near(event.position.y, slotConfig.hoverHeight) &&
                near(event.position.z,
                    42.0f + slotConfig.crystalRemoteSpawnMargin) &&
                near(event.direction.x, toWallX / toWallLength) &&
                event.direction.y == 0.0f &&
                near(event.direction.z, toWallZ / toWallLength) &&
                near(event.oscillationPhase, 0.0f);
        }
        crystalStartCues += slotBoss.DidBeginCrystalLaunchThisStep() ? 1 : 0;
        slotLaunched |= std::any_of(slotBoss.GetSpikeSlots().begin(),
            slotBoss.GetSpikeSlots().end(), [](const BossCrystalSlot& slot) {
                return slot.launchTime > 0.0f;
            });
        if (slotLaunched && !slotPreservedDuringCruise) {
            slotBoss.BeginBehavior(BossMode::Cruise);
            slotPreservedDuringCruise = std::any_of(
                slotBoss.GetSpikeSlots().begin(),
                slotBoss.GetSpikeSlots().end(),
                [](const BossCrystalSlot& slot) {
                    return slot.launchTime > 0.0f;
                });
        }
        slotFired |= HasAttack(events, BossAttackType::CrystalSpike);
        if (slotFired) {
            slotReloaded |= std::any_of(slotBoss.GetSpikeSlots().begin(),
                slotBoss.GetSpikeSlots().end(),
                [](const BossCrystalSlot& slot) {
                    return slot.reloadTime > 0.0f;
                });
        }
    }
    if (!slotLaunched || !slotPreservedDuringCruise || !slotFired ||
        !slotReloaded ||
        crystalStartCues != 1 || !remoteSpikeShot || !cruiseFacedTravel) {
        std::puts("FAIL: crystal slot did not launch, cue once, fire and reload");
        return 1;
    }
    BossCombatConfig cubeConfig = slotConfig;
    cubeConfig.crystalSpikeInitialDelay = 100.0f;
    cubeConfig.crystalCubeInitialDelay = 0.05f;
    cubeConfig.crystalCubeInterval = 0.4f;
    BattleBoss cubeBoss(cubeConfig);
    cubeBoss.Reset({0.0f, cubeConfig.hoverHeight, 20.0f});
    cubeBoss.BeginBehavior(BossMode::Idle);
    int cubeShots = 0;
    for (int step = 0; step < 180 && cubeShots < 2; ++step) {
        for (const BossAttackEvent& event :
                cubeBoss.Update(kStep, {0.0f, 1.7f, 0.0f})) {
            if (event.type != BossAttackType::CrystalCube) continue;
            const float lane = cubeShots == 0 ? 0.3f : 1.0f;
            const float minimumX = -24.0f + cubeConfig.coreRadius;
            const float maximumX = 24.0f - cubeConfig.coreRadius;
            const float toWallX = -event.position.x;
            const float toWallZ = -16.0f - event.position.z;
            const float toWallLength = std::hypot(toWallX, toWallZ);
            if (!near(event.position.x,
                    minimumX + (maximumX - minimumX) * lane) ||
                !near(event.direction.x, toWallX / toWallLength) ||
                event.direction.y != 0.0f ||
                !near(event.direction.z, toWallZ / toWallLength) ||
                !near(event.oscillationPhase,
                    cubeShots * std::numbers::pi_v<float> * 0.5f)) {
                std::puts("FAIL: remote Cube lane or oscillation sequence");
                return 1;
            }
            ++cubeShots;
        }
    }
    if (cubeShots != 2) {
        std::puts("FAIL: remote Cube launch sequence stopped early");
        return 1;
    }
    BossCombatConfig scheduleConfig = config.boss;
    scheduleConfig.idleDecisionInterval = 100.0f;
    scheduleConfig.crystalSpikeInitialDelay = 0.05f;
    scheduleConfig.crystalCubeInitialDelay = 0.10f;
    scheduleConfig.crystalSpikeInterval = 100.0f;
    scheduleConfig.crystalCubeInterval = 100.0f;
    scheduleConfig.crystalExitWorldY = 8.0f;
    for (const BossMode mode : {BossMode::Idle, BossMode::Boxer, BossMode::Charge,
            BossMode::SpreadCounter}) {
        BattleBoss scheduledBoss(scheduleConfig);
        scheduledBoss.Reset({0.0f, scheduleConfig.hoverHeight, 20.0f});
        scheduledBoss.BeginBehavior(mode);
        int startedInMode = 0;
        int spikeShots = 0;
        int cubeShotsInMode = 0;
        for (int step = 0; step < 45; ++step) {
            const BossMode modeBeforeUpdate = scheduledBoss.GetMode();
            const auto events = scheduledBoss.Update(kStep, distantPlayer);
            if (modeBeforeUpdate == mode &&
                scheduledBoss.DidBeginCrystalLaunchThisStep()) {
                ++startedInMode;
            }
            for (const BossAttackEvent& event : events) {
                spikeShots += event.type == BossAttackType::CrystalSpike;
                cubeShotsInMode += event.type == BossAttackType::CrystalCube;
            }
        }
        if (startedInMode != 2 || spikeShots != 1 ||
            cubeShotsInMode != 1) {
            std::printf("FAIL: regular crystals in Boss mode %d: starts=%d spike=%d cube=%d\n",
                static_cast<int>(mode), startedInMode, spikeShots,
                cubeShotsInMode);
            return 1;
        }
    }
    BossCombatConfig pausedCrystalConfig = scheduleConfig;
    pausedCrystalConfig.crystalSpikeInitialDelay = 0.35f;
    pausedCrystalConfig.crystalCubeInitialDelay = 0.35f;
    BossCombatConfig risingCrystalConfig = scheduleConfig;
    risingCrystalConfig.crystalExitWorldY = config.boss.crystalExitWorldY;
    for (const BossMode pausedMode : {BossMode::Cruise,
            BossMode::NeedleCombo}) {
        BattleBoss pausedCrystalBoss(pausedCrystalConfig);
        pausedCrystalBoss.Reset({0.0f, pausedCrystalConfig.hoverHeight, 20.0f});
        pausedCrystalBoss.BeginBehavior(BossMode::Idle);
        for (int step = 0; step < 6; ++step)
            pausedCrystalBoss.Update(kStep, distantPlayer);
        pausedCrystalBoss.BeginBehavior(pausedMode);
        for (int step = 0; step < 30; ++step) {
            const auto events = pausedCrystalBoss.Update(kStep, distantPlayer);
            if (pausedCrystalBoss.GetMode() != pausedMode ||
                pausedCrystalBoss.DidBeginCrystalLaunchThisStep() ||
                HasAttack(events, BossAttackType::CrystalSpike) ||
                HasAttack(events, BossAttackType::CrystalCube)) {
                std::printf("FAIL: Boss mode %d started a regular crystal launch\n",
                    static_cast<int>(pausedMode));
                return 1;
            }
        }
        pausedCrystalBoss.BeginBehavior(BossMode::Idle);
        for (int step = 0; step < 12; ++step) {
            pausedCrystalBoss.Update(kStep, distantPlayer);
            if (pausedCrystalBoss.DidBeginCrystalLaunchThisStep()) {
                std::puts("FAIL: paused crystal timer caught up immediately");
                return 1;
            }
        }
        bool resumedCrystalLaunch = false;
        for (int step = 0; step < 10; ++step) {
            pausedCrystalBoss.Update(kStep, distantPlayer);
            resumedCrystalLaunch |= pausedCrystalBoss.DidBeginCrystalLaunchThisStep();
        }
        if (!resumedCrystalLaunch) {
            std::printf("FAIL: regular crystal timer did not resume after Boss mode %d\n",
                static_cast<int>(pausedMode));
            return 1;
        }
        BattleBoss risingCrystalBoss(risingCrystalConfig);
        risingCrystalBoss.Reset({0.0f, risingCrystalConfig.hoverHeight, 20.0f});
        risingCrystalBoss.BeginBehavior(BossMode::Idle);
        bool beganRising = false;
        for (int step = 0; step < 6; ++step) {
            risingCrystalBoss.Update(kStep, distantPlayer);
            beganRising |= risingCrystalBoss.DidBeginCrystalLaunchThisStep();
        }
        risingCrystalBoss.BeginBehavior(pausedMode);
        int completedWhilePaused = 0;
        for (int step = 0; step < 60; ++step) {
            const BossMode modeBeforeUpdate = risingCrystalBoss.GetMode();
            for (const BossAttackEvent& event :
                    risingCrystalBoss.Update(kStep, distantPlayer)) {
                if (modeBeforeUpdate == pausedMode &&
                    event.type == BossAttackType::CrystalSpike)
                    ++completedWhilePaused;
            }
        }
        if (!beganRising || completedWhilePaused != 1) {
            std::printf("FAIL: an already rising crystal did not finish during Boss mode %d\n",
                static_cast<int>(pausedMode));
            return 1;
        }
    }
    const auto replayCrystalCadence = [&](int renderFps) {
        BossCombatConfig cadenceConfig = scheduleConfig;
        cadenceConfig.crystalSpikeInitialDelay = 0.15f;
        cadenceConfig.crystalCubeInitialDelay = 0.30f;
        cadenceConfig.crystalSpikeInterval = 0.60f;
        cadenceConfig.crystalCubeInterval = 0.90f;
        BattleBoss cadenceBoss(cadenceConfig);
        cadenceBoss.Reset({0.0f, cadenceConfig.hoverHeight, 20.0f});
        cadenceBoss.BeginBehavior(BossMode::Idle);
        std::vector<std::pair<int, BossAttackType>> shots;
        int accumulatedTicks = 0;
        int tick = 0;
        for (int frame = 0; frame < renderFps * 6; ++frame) {
            accumulatedTicks += 60;
            while (accumulatedTicks >= renderFps) {
                accumulatedTicks -= renderFps;
                if (tick == 30) cadenceBoss.BeginBehavior(BossMode::SpreadCounter);
                if (tick == 150) cadenceBoss.BeginBehavior(BossMode::NeedleCombo);
                if (tick == 180) cadenceBoss.BeginBehavior(BossMode::Charge);
                if (tick == 240) cadenceBoss.BeginBehavior(BossMode::Cruise);
                if (tick == 300) cadenceBoss.BeginBehavior(BossMode::Idle);
                for (const BossAttackEvent& event :
                        cadenceBoss.Update(kStep, distantPlayer)) {
                    if (event.type == BossAttackType::CrystalSpike ||
                        event.type == BossAttackType::CrystalCube)
                        shots.emplace_back(tick, event.type);
                }
                ++tick;
            }
        }
        return shots;
    };
    const auto shotsAt30 = replayCrystalCadence(30);
    const auto shotsAt60 = replayCrystalCadence(60);
    const auto shotsAt120 = replayCrystalCadence(120);
    const int spikeCount = static_cast<int>(std::count_if(shotsAt60.begin(),
        shotsAt60.end(), [](const auto& shot) {
            return shot.second == BossAttackType::CrystalSpike;
        }));
    const int cubeCount = static_cast<int>(shotsAt60.size()) - spikeCount;
    if (shotsAt30 != shotsAt60 || shotsAt120 != shotsAt60 ||
        spikeCount < 3 || cubeCount < 2) {
        std::printf("FAIL: regular crystal cadence depends on render FPS or stopped: spike=%d cube=%d\n",
            spikeCount, cubeCount);
        return 1;
    }
    BattleBoss resetCrystalBoss(scheduleConfig);
    resetCrystalBoss.Reset({0.0f, scheduleConfig.hoverHeight, 20.0f});
    resetCrystalBoss.BeginBehavior(BossMode::Idle);
    for (int step = 0; step < 6; ++step)
        resetCrystalBoss.Update(kStep, distantPlayer);
    resetCrystalBoss.Reset({0.0f, scheduleConfig.hoverHeight, 20.0f});
    resetCrystalBoss.BeginBehavior(BossMode::Idle);
    for (int step = 0; step < 2; ++step) {
        resetCrystalBoss.Update(kStep, distantPlayer);
        if (resetCrystalBoss.DidBeginCrystalLaunchThisStep()) {
            std::puts("FAIL: Boss reset retained an elapsed crystal timer");
            return 1;
        }
    }
    boss.Reset({0.0f, config.boss.hoverHeight, 20.0f});
    boss.BeginBehavior(BossMode::SpreadCounter);
    bool burstHit = false;
    for (int step = 0; step < 150; ++step) {
        burstHit |= HasAttack(boss.Update(kStep, player),
            BossAttackType::SpreadBurst);
    }
    if (!boxerHit || !needleHit || crystalShots != 10 || !burstHit) {
        std::printf("FAIL: Boss modes boxer=%d needle=%d crystal=%d burst=%d\n",
            boxerHit, needleHit, crystalShots, burstHit);
        return 1;
    }
    BossCombatConfig knockbackConfig = config.boss;
    knockbackConfig.idleMoveSpeed = 0.0f;
    knockbackConfig.spreadPressureRetreatSpeed = 0.0f;
    knockbackConfig.idleDecisionInterval = 100.0f;
    knockbackConfig.crystalSpikeInitialDelay = 100.0f;
    knockbackConfig.crystalCubeInitialDelay = 100.0f;
    const auto measureKnockback = [&](float distance) {
        BattleBoss testBoss(knockbackConfig);
        testBoss.Reset({0.0f, knockbackConfig.hoverHeight, 20.0f});
        testBoss.BeginBehavior(BossMode::Idle);
        if (!testBoss.ReceiveHit(1)) return -1.0f;
        testBoss.ApplyKnockback({0.0f, knockbackConfig.hoverHeight, 10.0f},
            distance);
        testBoss.Update(kStep, distantPlayer);
        if (std::abs(testBoss.GetPosition().z - 20.0f -
                distance * 2.0f / knockbackConfig.lightKnockbackDuration *
                    kStep) > 0.001f) {
            return -1.0f;
        }
        if (std::abs(testBoss.GetPreviousPosition().z - 20.0f) > 0.001f)
            return -1.0f;
        for (int step = 1; step < 30; ++step)
            testBoss.Update(kStep, distantPlayer);
        for (int step = 30; step < 60; ++step)
            testBoss.Update(kStep, distantPlayer);
        const float traveled = testBoss.GetPosition().z - 20.0f;
        testBoss.Reset({0.0f, knockbackConfig.hoverHeight, 20.0f});
        testBoss.BeginBehavior(BossMode::Idle);
        testBoss.Update(kStep, distantPlayer);
        if (std::abs(testBoss.GetPosition().z - 20.0f) > 0.001f)
            return -1.0f;
        return traveled;
    };
    const float punchTravel = measureKnockback(
        config.boss.punchKnockbackDistance);
    const float rocketTravel = measureKnockback(
        config.boss.rocketKnockbackDistance);
    if (punchTravel < 1.7f || rocketTravel < punchTravel + 0.5f) {
        std::puts("FAIL: Boss Punch or Rocket knockback distance");
        return 1;
    }
    BattleBoss staggerBoss(knockbackConfig);
    for (const BossMode mode : {BossMode::Boxer, BossMode::SpreadCounter}) {
        staggerBoss.Reset({0.0f, knockbackConfig.hoverHeight, 20.0f});
        staggerBoss.BeginBehavior(mode);
        staggerBoss.BeginUltimateKnockdown({0.0f, 0.0f, 1.0f});
        if (staggerBoss.GetMode() != BossMode::UltimateKnockdown ||
            staggerBoss.GetNeedlePose() != BossNeedlePose::Spread) {
            std::puts("FAIL: Ultimate did not interrupt Boss attack mode");
            return 1;
        }
    }
    staggerBoss.Reset({0.0f, knockbackConfig.hoverHeight, 20.0f});
    staggerBoss.BeginBehavior(BossMode::Boxer);
    staggerBoss.ApplyKnockback({0.0f, knockbackConfig.hoverHeight, 10.0f},
        knockbackConfig.punchKnockbackDistance);
    if (staggerBoss.GetMode() != BossMode::Boxer) {
        std::puts("FAIL: light Boss hit interrupted Boxer");
        return 1;
    }
    staggerBoss.Reset({0.0f, knockbackConfig.hoverHeight, 20.0f});
    staggerBoss.BeginBehavior(BossMode::Idle);
    const float facingBefore = staggerBoss.GetVisualPose().rootRotation.y;
    staggerBoss.BeginUltimateKnockdown({0.0f, 0.0f, 1.0f});
    staggerBoss.Update(kStep, {10.0f, knockbackConfig.hoverHeight, 20.0f});
    if (staggerBoss.GetMode() != BossMode::UltimateKnockdown ||
        std::abs(std::remainder(
            staggerBoss.GetVisualPose().rootRotation.y - facingBefore -
                knockbackConfig.defeatRotationYSpeed * kStep,
            2.0f * std::numbers::pi_v<float>)) > 0.001f) {
        std::puts("FAIL: knocked-down Boss used normal player-facing turn");
        return 1;
    }
    BattleBoss boundaryBoss(knockbackConfig);
    boundaryBoss.Reset({0.0f, knockbackConfig.hoverHeight,
        42.0f - knockbackConfig.coreRadius - 0.05f});
    boundaryBoss.BeginBehavior(BossMode::Idle);
    boundaryBoss.ApplyKnockback({0.0f, knockbackConfig.hoverHeight, 30.0f},
        knockbackConfig.rocketKnockbackDistance);
    for (int step = 0; step < 45; ++step)
        boundaryBoss.Update(kStep, distantPlayer);
    if (boundaryBoss.GetPosition().z > 42.0f -
            knockbackConfig.coreRadius + 0.001f) {
        std::puts("FAIL: Boss knockback crossed battlefield boundary");
        return 1;
    }
    boundaryBoss.Reset({0.0f, knockbackConfig.hoverHeight, -7.0f});
    boundaryBoss.BeginBehavior(BossMode::Idle);
    boundaryBoss.ApplyKnockback({0.0f, knockbackConfig.hoverHeight, 3.0f},
        knockbackConfig.punchKnockbackDistance);
    boundaryBoss.Update(kStep, distantPlayer);
    if (boundaryBoss.GetPosition().z >= -7.0f ||
        boundaryBoss.GetPosition().z < -16.0f +
            knockbackConfig.coreRadius - 0.001f) {
        std::puts("FAIL: Boss could not enter the former Base area or crossed the wall");
        return 1;
    }
    BattleBoss knockdownBoss(knockbackConfig);
    knockdownBoss.Reset({0.0f, knockbackConfig.hoverHeight, 20.0f});
    knockdownBoss.BeginBehavior(BossMode::Idle);
    const float uprightYaw = knockdownBoss.GetVisualPose().rootRotation.y;
    if (!knockdownBoss.ReceiveHit(1)) return 1;
    knockdownBoss.BeginUltimateKnockdown({1.0f, 0.0f, 0.25f});
    const int hitPointsBeforeGroundHit = knockdownBoss.GetHitPoints();
    if (!knockdownBoss.ReceiveHit(1) ||
        knockdownBoss.GetHitPoints() != hitPointsBeforeGroundHit - 1 ||
        knockdownBoss.GetMode() != BossMode::UltimateKnockdown) {
        std::puts("FAIL: a nonlethal hit interrupted the knockdown or dealt no damage");
        return 1;
    }
    bool touchedGroundAfterHit = false;
    bool pausedOnGround = false;
    bool startedGettingUp = false;
    bool sawInterpolatedGetUp = false;
    bool getUpUsesShortestRotation = true;
    bool sawSmallExplosion = false;
    int groundedPauseSteps = 0;
    for (int step = 0; step < 500 && knockdownBoss.IsUltimateKnockedDown(); ++step) {
        const auto attacks = knockdownBoss.Update(kStep, distantPlayer);
        if (!attacks.empty()) {
            std::puts("FAIL: Boss attacked while knocked down");
            return 1;
        }
        touchedGroundAfterHit |= knockdownBoss.GetPosition().y <=
            knockbackConfig.coreRadius + 0.001f;
        pausedOnGround |= touchedGroundAfterHit &&
            knockdownBoss.GetMode() == BossMode::UltimateKnockdown;
        if (touchedGroundAfterHit && knockdownBoss.GetMode() ==
                BossMode::UltimateKnockdown &&
            knockdownBoss.GetPosition().y <=
                knockbackConfig.coreRadius + 0.001f)
            ++groundedPauseSteps;
        startedGettingUp |= knockdownBoss.GetMode() ==
            BossMode::UltimateRecovering;
        sawInterpolatedGetUp |= knockdownBoss.GetMode() ==
                BossMode::UltimateRecovering &&
            knockdownBoss.GetPosition().y >
                knockbackConfig.coreRadius + 0.1f &&
            knockdownBoss.GetPosition().y <
                knockbackConfig.hoverHeight - 0.1f;
        if (knockdownBoss.GetMode() == BossMode::UltimateRecovering)
            getUpUsesShortestRotation &= std::abs(
                knockdownBoss.GetVisualPose().rootRotation.y - uprightYaw) <=
                std::numbers::pi_v<float> + 0.01f;
        sawSmallExplosion |= knockdownBoss.DidEmitDefeatSmallExplosionThisStep();
    }
    if (!touchedGroundAfterHit || !pausedOnGround || !startedGettingUp ||
        !sawInterpolatedGetUp || !getUpUsesShortestRotation ||
        groundedPauseSteps < 20 ||
        sawSmallExplosion || knockdownBoss.GetMode() != BossMode::Idle ||
        std::abs(knockdownBoss.GetPosition().y -
            knockbackConfig.hoverHeight) > 0.001f ||
        knockdownBoss.GetPosition().x >=
            FirstPersonTuning::kBattlefieldMaximumX -
                knockbackConfig.coreRadius - 0.1f) {
        std::puts("FAIL: nonlethal Ultimate fall, pause or get-up");
        return 1;
    }
    knockdownBoss.Reset({0.0f, knockbackConfig.hoverHeight, 20.0f});
    if (knockdownBoss.IsUltimateKnockedDown()) return 1;
    knockdownBoss.BeginBehavior(BossMode::Idle);
    if (!knockdownBoss.ReceiveHit(knockbackConfig.coreHitPoints / 2 + 1))
        return 1;
    knockdownBoss.BeginUltimateKnockdown({0.0f, 0.0f, 1.0f});
    for (int step = 0; step < 500 && knockdownBoss.IsUltimateKnockedDown(); ++step)
        knockdownBoss.Update(kStep, distantPlayer);
    knockdownBoss.Update(kStep, distantPlayer);
    if (knockdownBoss.GetMode() != BossMode::NeedleCombo) {
        std::puts("FAIL: Ultimate knockdown lost the pending Needle Combo");
        return 1;
    }
    if (!boss.ReceiveHit(3) || boss.GetHitPoints() != 17 ||
        !boss.ReceiveHit(17) || boss.GetHitPoints() != 1 ||
        boss.ReceiveHit(1)) {
        std::puts("FAIL: Boss core did not lock at one HP");
        return 1;
    }
    bool enteredFinalBarrage = false;
    for (int step = 0; step < 600; ++step) {
        boss.Update(kStep, player);
        enteredFinalBarrage |= boss.GetMode() == BossMode::FullBarrage;
    }
    boss.BeginBehavior(BossMode::NeedleCombo);
    for (int step = 0; step < 15; ++step)
        boss.Update(kStep, player);
    const float coneBeforeDefeat = boss.GetVisualPose().cones[0].rootTranslation.x;
    if (boss.GetNeedlePose() != BossNeedlePose::NeedleStrike ||
        std::abs(coneBeforeDefeat) < 0.2f) {
        std::printf("FAIL: Boss defeat pose test did not start from NeedleCombo (pose=%d rootX=%.3f rotY=%.3f mode=%d)\n",
            static_cast<int>(boss.GetNeedlePose()), coneBeforeDefeat,
            boss.GetVisualPose().cones[0].rotation.y,
            static_cast<int>(boss.GetMode()));
        return 1;
    }
    const float pitchBeforeDefeat = boss.GetVisualPose().rootRotation.x;
    if (!enteredFinalBarrage || !boss.ReceiveHit(1) ||
        boss.GetMode() != BossMode::Defeating ||
        boss.GetNeedlePose() != BossNeedlePose::Spread ||
        boss.ReceiveHit(1)) {
        std::puts("FAIL: Boss final barrage did not unlock defeat");
        return 1;
    }
    if (std::abs(boss.GetVisualPose().cones[0].rootTranslation.x -
            coneBeforeDefeat) > 0.001f) {
        std::puts("FAIL: Boss cone snapped when defeat began");
        return 1;
    }
    if (std::abs(boss.GetVisualPose().rootRotation.x -
            pitchBeforeDefeat) > 0.001f) {
        std::puts("FAIL: Boss root pitch snapped at the start of defeat");
        return 1;
    }
    boss.BeginUltimateKnockdown({1.0f, 0.0f, 0.0f});
    if (boss.GetMode() != BossMode::Defeating) {
        std::puts("FAIL: lethal Ultimate did not begin defeat immediately");
        return 1;
    }
    bool roseAfterDefeat = false;
    bool touchedGround = false;
    bool bounced = false;
    bool emittedSmallExplosion = false;
    const float defeatStartHeight = boss.GetPosition().y;
    for (int step = 0; step < 500 && !boss.IsDefeated(); ++step) {
        const std::vector<BossAttackEvent> attacks = boss.Update(kStep, player);
        if (!attacks.empty()) {
            std::puts("FAIL: Boss attacked during defeat");
            return 1;
        }
        roseAfterDefeat |= boss.GetPosition().y > defeatStartHeight + 0.05f;
        touchedGround |= boss.GetPosition().y <=
            config.boss.coreRadius + 0.001f;
        bounced |= touchedGround && boss.GetPosition().y >
            config.boss.coreRadius + 0.05f;
        emittedSmallExplosion |=
            boss.DidEmitDefeatSmallExplosionThisStep();
    }
    if (!boss.IsDefeated() || !roseAfterDefeat || !touchedGround ||
        !bounced || !emittedSmallExplosion) {
        std::puts("FAIL: Boss launch, bounce, explosion or pause was incorrect");
        return 1;
    }
    std::puts("PASS: Boss modes, attacks, core damage and defeat");
    return 0;
}
