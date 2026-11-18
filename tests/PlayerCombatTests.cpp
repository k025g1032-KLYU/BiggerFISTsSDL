#include "Collision/Collision.h"
#include "Data/PlayerCombatConfig.h"
#include "Game/FirstPersonGame.h"
#include "Gameplay/Player/PlayerVitality.h"
#include "Gameplay/SimulationTiming.h"
#include "Rendering/FirstPersonScenePresenter.h"

#include <cmath>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>

namespace {
constexpr float kStep = static_cast<float>(SimulationTiming::kFixedStepSeconds);

bool Expect(bool value, const char* description) {
    if (!value) {
        std::printf("FAIL: %s\n", description);
    }
    return value;
}
}

int main(int argc, char** argv) {
    if (argc != 2) {
        std::puts("FAIL: expected player combat config path");
        return 1;
    }
    bool success = true;
    PlayerCombatConfig config;
    std::string error;
    success &= Expect(LoadPlayerCombatConfig(argv[1], config, error) &&
        config.maximumHitPoints == 5 && config.maximumShieldLayers == 3 &&
        std::abs(config.chargeTime - 0.55f) < 0.0001f,
        "Original player combat defaults load from the data file");
    success &= Expect(!LoadPlayerCombatConfig(std::filesystem::path(argv[1]).parent_path() /
        "missing-player-combat.cfg", config, error) &&
        error.find("missing-player-combat.cfg") != std::string::npos,
        "A missing config reports its filename");
    const std::filesystem::path invalidPath = std::filesystem::temp_directory_path() /
        "BiggerFISTsSDL-invalid-player-combat.cfg";
    {
        std::ofstream output(invalidPath);
        output << "chargeTime 0\n";
    }
    const bool acceptedZeroCharge = LoadPlayerCombatConfig(invalidPath, config, error);
    std::filesystem::remove(invalidPath);
    success &= Expect(!acceptedZeroCharge && error.find("chargeTime") != std::string::npos,
        "A zero charge duration is rejected with the key name");

    PlayerVitality vitality(config);
    success &= Expect(vitality.GetHitPoints() == 5 && vitality.GetShieldLayers() == 3,
        "Reset starts with five HP and three shield layers");
    const PlayerHitResult shieldHit = vitality.ReceiveHit(PlayerHitType::Projectile);
    success &= Expect(shieldHit.shieldLayersLost == 1 &&
        shieldHit.shieldImpact == ShieldImpactState::TwoOrMoreRemaining &&
        !shieldHit.didDamageHitPoints && vitality.GetShieldLayers() == 2,
        "Projectile leaves two layers and reports the blue shield state");
    const PlayerHitResult oneLayerHit = vitality.ReceiveHit(PlayerHitType::Projectile);
    success &= Expect(oneLayerHit.shieldImpact == ShieldImpactState::OneRemaining &&
        vitality.GetShieldLayers() == 1,
        "Projectile leaves one layer and reports the yellow shield state");
    const PlayerHitResult brokenShieldHit = vitality.ReceiveHit(PlayerHitType::Projectile);
    success &= Expect(brokenShieldHit.shieldImpact == ShieldImpactState::Broken &&
        vitality.GetShieldLayers() == 0,
        "Projectile breaks the last layer and reports the red shield state");
    vitality.Reset();
    vitality.ReceiveHit(PlayerHitType::Projectile);
    vitality.Update(2.0f);
    success &= Expect(vitality.GetShieldLayers() == 2,
        "Shield does not recharge early");
    vitality.Update(1.0f);
    success &= Expect(vitality.GetShieldLayers() == 3,
        "Shield recharges after three seconds");
    const PlayerHitResult chargeHit = vitality.ReceiveHit(PlayerHitType::ChargeUnit);
    success &= Expect(chargeHit.shieldLayersLost == 3 &&
        chargeHit.shieldImpact == ShieldImpactState::Broken &&
        vitality.GetShieldLayers() == 0 && vitality.GetHitPoints() == 5,
        "Charge impact clears all shields and reports the red shield state");
    const PlayerHitResult hitPointsHit = vitality.ReceiveHit(PlayerHitType::Projectile);
    success &= Expect(hitPointsHit.didDamageHitPoints &&
        hitPointsHit.shieldImpact == ShieldImpactState::None &&
        hitPointsHit.hitPointsAfterHit == 4,
        "Unshielded projectile consumes HP without a shield visual");
    vitality.Reset();
    const PlayerHitResult burstHit = vitality.ReceiveHit(PlayerHitType::BossSpreadBurst);
    success &= Expect(burstHit.shieldLayersLost == 3 &&
        burstHit.shieldImpact == ShieldImpactState::Broken &&
        vitality.GetHitPoints() == 5,
        "Spread burst reports the red shield state");
    vitality.Reset();
    vitality.ReceiveHit(PlayerHitType::Projectile);
    const PlayerHitResult partialChargeHit = vitality.ReceiveHit(PlayerHitType::ChargeUnit);
    success &= Expect(partialChargeHit.shieldLayersLost == 2 &&
        partialChargeHit.shieldImpact == ShieldImpactState::Broken,
        "Charge impact also reports red when fewer layers remain");
    vitality.Reset();
    const PlayerHitResult finisherHit = vitality.ReceiveHit(
        PlayerHitType::NeedleFinisher);
    success &= Expect(finisherHit.didDamageHitPoints &&
        finisherHit.shieldImpact == ShieldImpactState::None &&
        vitality.GetHitPoints() == 4 && vitality.GetShieldLayers() == 3,
        "Needle finisher damages HP through remaining shield");
    PlayerCombatConfig extendedShieldConfig = config;
    extendedShieldConfig.maximumShieldLayers = 4;
    PlayerVitality extendedShield(extendedShieldConfig);
    const PlayerHitResult extendedHit = extendedShield.ReceiveHit(PlayerHitType::Projectile);
    success &= Expect(extendedHit.shieldImpact ==
        ShieldImpactState::TwoOrMoreRemaining && extendedShield.GetShieldLayers() == 3,
        "More than three shield layers still use the blue state");

    const Collision::SweepHit movingHit = Collision::SweepSphereAgainstMovingSphere(
        {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, 0.5f,
        {0.0f, 0.0f, -10.0f}, {0.0f, 0.0f, 10.0f}, 0.5f);
    success &= Expect(movingHit.didHit && movingHit.time > 0.0f &&
        movingHit.time < 1.0f,
        "Relative sweep detects a fast target crossing a stationary fist");
    success &= Expect(!Collision::SweepSphereAgainstMovingSphere(
        {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, 0.5f,
        {5.0f, 0.0f, -10.0f}, {5.0f, 0.0f, 10.0f}, 0.5f).didHit,
        "Relative sweep rejects a distant target");

    PlayerMovement movement(0.05f, config);
    movement.StartChargeImpact({0.0f, 0.0f, 1.0f}, true);
    movement.Update(kStep, 0.0f, -1.0f, 0.0f);
    success &= Expect(movement.GetImpactState() == PlayerImpactState::Knockback &&
        movement.GetVelocity().z > 0.0f,
        "Shielded charge impact overrides normal movement");
    movement.Reset({0.0f, 1.7f, 0.0f});
    movement.StartChargeImpact({0.0f, 0.0f, 1.0f}, false);
    movement.Update(kStep, 0.0f, -1.0f, 0.0f);
    success &= Expect(movement.GetImpactState() == PlayerImpactState::Holding &&
        std::abs(movement.GetVelocity().z) < 0.0001f,
        "Unshielded charge holds before knockback");
    for (int frame = 0; frame < 6; ++frame) {
        movement.Update(kStep, 0.0f, -1.0f, 0.0f);
    }
    success &= Expect(movement.GetImpactState() == PlayerImpactState::Knockback,
        "Unshielded charge enters knockback after the hold");
    movement.StartBurstImpact({1.0f, 0.0f, 0.0f});
    success &= Expect(movement.GetVelocity().x > 0.0f &&
        movement.GetImpactState() == PlayerImpactState::Knockback,
        "Spread burst applies its own knockback");
    movement.StartBurstImpact({std::numeric_limits<float>::infinity(), 0.0f, 0.0f});
    success &= Expect(std::isfinite(movement.GetVelocity().x) &&
        std::isfinite(movement.GetVelocity().z),
        "Invalid impact directions fall back to the player heading");
    movement.StartBossBodyPush({-1.0f, 0.0f, 0.0f});
    success &= Expect(movement.GetImpactState() ==
            PlayerImpactState::Knockback &&
        std::abs(movement.GetVelocity().x +
            config.bossBodyPushSpeed) < 0.0001f,
        "Boss body contact pushes without a damage event");
    for (int frame = 0; frame < 24; ++frame) {
        movement.Update(kStep, 0.0f, 0.0f, 0.0f);
    }
    success &= Expect(movement.GetImpactState() ==
        PlayerImpactState::None,
        "Boss body push ends after its configured duration");
    movement.Reset({0.0f, 1.7f, -7.8f});
    movement.SetResearchInstituteCollisionEnabled(true);
    movement.Update(kStep, 0.0f, 0.0f, 0.0f);
    success &= Expect(movement.GetPosition().z <= -7.8f + 0.0001f,
        "Player can enter the former Research Institute collision circle");

    PunchArm left(PunchArmSide::Left, config);
    PunchArm right(PunchArmSide::Right, config);
    const Vector3 origin{0.0f, 1.7f, 0.0f};
    left.Reset(origin, 0.0f);
    right.Reset(origin, 0.0f);
    left.Update(kStep, origin, 0.0f, {true, false});
    right.Update(kStep, origin, 0.0f, {false, true});
    left.Update(kStep, origin, 0.0f, {});
    success &= Expect(left.GetState() == PunchArmState::Ready &&
        right.GetState() == PunchArmState::Charging,
        "One arm can cancel while the other continues charging");
    left.Update(kStep, origin, 0.0f, {true, false}, false);
    success &= Expect(left.GetState() == PunchArmState::Ready,
        "Impact prevents a new charge without interrupting the other arm");
    PlayerCombatConfig fastCharge = config;
    fastCharge.chargeTime = 0.1f;
    PunchArm configurable(PunchArmSide::Left, fastCharge);
    configurable.Reset(origin, 0.0f);
    configurable.Update(kStep, origin, 0.0f, {true, false});
    for (int frame = 0; frame < 7; ++frame) {
        configurable.Update(kStep, origin, 0.0f, {true, false});
    }
    const Vector3 visualShake = configurable.GetChargedVisualOffset();
    success &= Expect(configurable.GetState() == PunchArmState::Charged &&
        std::hypot(visualShake.x, visualShake.y, visualShake.z) > 0.0f,
        "Injected combat data changes charge timing and charged visual feedback");

    FirstPersonCamera bobCamera(config);
    bobCamera.Reset({0.0f, 0.0f, 0.0f});
    float largestBob = 0.0f;
    for (int frame = 0; frame < 120; ++frame) {
        bobCamera.Follow({0.0f, 0.0f, 0.0f}, kStep, 4.8f);
        largestBob = std::max(largestBob,
            std::hypot(bobCamera.GetPosition().x, bobCamera.GetPosition().y));
    }
    success &= Expect(largestBob > 0.02f,
        "Moving at normal speed adds visible step bob");
    for (int frame = 0; frame < 90; ++frame) {
        bobCamera.Follow({0.0f, 0.0f, 0.0f}, kStep, 0.0f);
    }
    success &= Expect(std::hypot(bobCamera.GetPosition().x,
        bobCamera.GetPosition().y) < 0.0001f,
        "Step bob fades when movement stops");

    FirstPersonGame game(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{{"target", {0.0f, 4.55f, 4.5f}, 3}}, config);
    GameInput punch{};
    punch.leftPunchKeyDown = true;
    for (int frame = 0; frame < 35; ++frame) {
        game.Update(kStep, punch, 0.0f, 0.0f);
    }
    game.Update(kStep, {}, 0.0f, 0.0f);
    success &= Expect(game.GetEvents().leftPunchBegan,
        "A full charge emits a Punch start event");
    for (int frame = 0; frame < 20; ++frame) {
        game.Update(kStep, {}, 0.0f, 0.0f);
    }
    success &= Expect(game.GetTargets().front().hitPoints == 2,
        "A long Punch window damages a target only once");
    GameInput projectile{};
    projectile.testProjectileHit.pressed = true;
    game.Update(kStep, projectile, 0.0f, 0.0f);
    success &= Expect(game.GetEvents().playerHit &&
        game.GetVitality().GetShieldLayers() == 2 &&
        game.GetCamera().GetShakeTimeRemaining() > 0.0f,
        "The test input applies shield damage and camera shake");
    GameInput reset{};
    reset.resetTarget.pressed = true;
    game.Update(kStep, reset, 0.0f, 0.0f);
    success &= Expect(game.GetTargets().front().hitPoints == 3 &&
        game.GetVitality().GetShieldLayers() == 3 &&
        game.GetVitality().GetHitPoints() == 5 &&
        game.GetLeftArm().GetState() == PunchArmState::Ready,
        "R restores Targets, player vitality and arm state");

    const PlayerHitResult finalShieldHit = game.ReceivePlayerHit(
        PlayerHitType::BossSpreadBurst);
    success &= Expect(finalShieldHit.shieldLayersLost == 3 &&
        game.GetPlayer().GetImpactState() == PlayerImpactState::Knockback,
        "Spread burst clears shields and starts knockback");
    game.StartNeedleStun();
    GameInput forward{};
    forward.moveY = -1.0f;
    game.Update(kStep, forward, 0.0f, 0.0f);
    success &= Expect(game.GetPlayer().GetImpactState() ==
            PlayerImpactState::NeedleStun &&
        std::hypot(game.GetPlayer().GetVelocity().x,
            game.GetPlayer().GetVelocity().z) < 0.0001f,
        "First Needle strike stuns movement");
    game.ReceivePlayerHit(PlayerHitType::NeedleFinisher,
        {0.0f, 0.0f, 1.0f});
    success &= Expect(game.GetVitality().GetHitPoints() == 4 &&
        game.GetPlayer().GetImpactState() == PlayerImpactState::Knockback,
        "Needle finisher applies direct HP damage and knockback");
    for (int frame = 0; frame < 51; ++frame) {
        game.Update(kStep, forward, 0.0f, 0.0f);
    }
    const Vector3 offlinePosition = game.GetPlayer().GetPosition();
    const float needleOfflineYaw = game.GetPlayer().GetBodyYaw();
    const float needleCameraYaw = game.GetCamera().GetYaw();
    game.Update(kStep, forward, 700.0f, 0.0f);
    for (int frame = 1; frame < 30; ++frame) {
        game.Update(kStep, forward, 0.0f, 0.0f);
    }
    success &= Expect(std::hypot(game.GetPlayer().GetPosition().x -
            offlinePosition.x, game.GetPlayer().GetPosition().z -
            offlinePosition.z) < 0.0001f,
        "Needle finisher delays and then blocks movement during shutdown");
    success &= Expect(game.IsSystemOffline() &&
        std::abs(game.GetCamera().GetYaw() - needleCameraYaw) > 0.1f &&
        std::abs(game.GetPlayer().GetBodyYaw() - needleOfflineYaw) < 0.0001f &&
        std::abs(game.GetPlayer().GetPreviousBodyYaw() - needleOfflineYaw) < 0.0001f,
        "Needle shutdown permits looking but freezes body yaw and interpolation");
    for (int hit = 0; hit < 5; ++hit) {
        game.ReceivePlayerHit(PlayerHitType::Projectile);
    }
    success &= Expect(game.GetVitality().IsDefeated() &&
        game.GetEvents().playerDefeated,
        "Zero HP exposes defeat without requiring a Game Over scene");
    game.Update(kStep, reset, 0.0f, 0.0f);

    FirstPersonGame practiceOfflineGame(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{}, config);
    practiceOfflineGame.TriggerPracticeOffline();
    practiceOfflineGame.Update(kStep, {}, 700.0f, 0.0f);
    const float practiceOfflineYaw = practiceOfflineGame.GetPlayer().GetBodyYaw();
    for (int frame = 0; frame < 60; ++frame)
        practiceOfflineGame.Update(kStep, {}, 0.0f, 0.0f);
    success &= Expect(practiceOfflineGame.IsSystemOffline() &&
        std::abs(practiceOfflineGame.GetPlayer().GetBodyYaw() -
            practiceOfflineYaw) < 0.0001f,
        "Practice shutdown also holds the robot body direction");
    for (int frame = 0; frame < 180 &&
            practiceOfflineGame.IsSystemOffline(); ++frame)
        practiceOfflineGame.Update(kStep, {}, 0.0f, 0.0f);
    practiceOfflineGame.Update(kStep, {}, 0.0f, 0.0f);
    const float practiceRestartTurn = std::abs(
        practiceOfflineGame.GetPlayer().GetBodyYaw() - practiceOfflineYaw);
    success &= Expect(!practiceOfflineGame.IsSystemOffline() &&
        practiceRestartTurn > 0.0001f && practiceRestartTurn < 0.2f,
        "The body resumes turning gradually after practice restart");

    FirstPersonGame movingGame(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{{"target", {-1.55f, 4.55f, -10.0f}, 2}}, config);
    for (int frame = 0; frame < 35; ++frame) {
        movingGame.Update(kStep, punch, 0.0f, 0.0f);
    }
    movingGame.Update(kStep, {}, 0.0f, 0.0f);
    movingGame.MoveTarget("target", {-1.55f, 4.55f, 0.0f});
    movingGame.MoveTarget("target", {-1.55f, 4.55f, 10.0f});
    movingGame.Update(kStep, {}, 0.0f, 0.0f);
    success &= Expect(movingGame.GetTargets().front().hitPoints == 1,
        "A target crossing the fist between fixed steps is hit once");
    for (int frame = 0; frame < 20; ++frame) {
        movingGame.Update(kStep, {}, 0.0f, 0.0f);
    }
    success &= Expect(movingGame.GetTargets().front().hitPoints == 1,
        "A target cannot take repeated damage from one Punch");

    FirstPersonGame rocketGame(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{{"target", {0.0f, 4.55f, 8.0f}, 3}}, config);
    GameInput rocket{};
    rocket.leftMouseDown = true;
    for (int frame = 0; frame < 35; ++frame) {
        rocketGame.Update(kStep, rocket, 0.0f, 0.0f);
    }
    rocketGame.Update(kStep, {}, 0.0f, 0.0f);
    for (int frame = 0; frame < 20; ++frame) {
        rocketGame.Update(kStep, {}, 0.0f, 0.0f);
    }
    success &= Expect(rocketGame.GetTargets().front().hitPoints == 2,
        "Rocket Punch penetrates without repeatedly damaging one target");

    PlayerMovement dodgeMovement(0.05f, config);
    dodgeMovement.Reset(origin);
    success &= Expect(dodgeMovement.TryStartDodge(1.0f, 0.0f) &&
        dodgeMovement.GetDodgeState() == PlayerDodgeState::Boosting &&
        !dodgeMovement.TryStartDodge(1.0f, 0.0f),
        "Dodge begins in the selected direction and cannot restart during cooldown");
    for (int frame = 0; frame < 10; ++frame) {
        dodgeMovement.Update(kStep, 0.0f, 0.0f, 0.0f);
    }
    success &= Expect(dodgeMovement.GetPosition().x > origin.x + 1.0f &&
        dodgeMovement.GetDodgeState() == PlayerDodgeState::Sliding,
        "Dodge boost advances for the original 0.14 second interval");

    FirstPersonGame ultimateGame(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{}, config);
    ultimateGame.EnableUltimate(true);
    GameInput bothRockets{};
    bothRockets.leftMouseDown = true;
    bothRockets.rightMouseDown = true;
    for (int frame = 0; frame < 40; ++frame) {
        ultimateGame.Update(kStep, bothRockets, 0.0f, 0.0f);
    }
    success &= Expect(ultimateGame.GetUltimateState() == UltimateState::Forming,
        "Two charged Rocket Punch arms begin Ultimate formation");
    GameInput cancelFormation = bothRockets;
    cancelFormation.shiftDown = true;
    ultimateGame.Update(kStep, cancelFormation, 0.0f, 0.0f);
    success &= Expect(ultimateGame.GetUltimateState() == UltimateState::Idle &&
        ultimateGame.GetLeftArm().GetState() == PunchArmState::Charged &&
        ultimateGame.GetRightArm().GetState() == PunchArmState::Charged,
        "A melee modifier cancels formation without losing either Rocket charge");
    ultimateGame.Update(kStep, cancelFormation, 0.0f, 0.0f);
    success &= Expect(ultimateGame.GetUltimateState() == UltimateState::Idle,
        "Holding the melee modifier prevents immediate formation reentry");
    ultimateGame.Update(kStep, bothRockets, 0.0f, 0.0f);
    success &= Expect(ultimateGame.GetUltimateState() == UltimateState::Forming,
        "Releasing the melee modifier allows charged Rockets to form again");
    for (int frame = 0; frame < 181; ++frame) {
        ultimateGame.Update(kStep, bothRockets, 0.0f, 0.0f);
    }
    success &= Expect(ultimateGame.GetUltimateState() == UltimateState::Ready,
        "Ultimate becomes ready after three seconds of formation");
    GameInput readyMelee = bothRockets;
    readyMelee.rightPunchKeyDown = true;
    ultimateGame.Update(kStep, readyMelee, 0.0f, 0.0f);
    success &= Expect(ultimateGame.GetUltimateState() == UltimateState::Ready,
        "Melee input does not cancel an already committed Ultimate");
    ultimateGame.Update(kStep, {}, 0.0f, 0.0f);
    success &= Expect(ultimateGame.GetEvents().ultimateLaunched &&
        ultimateGame.GetUltimateState() == UltimateState::Flying,
        "Releasing both charged arms launches the combined fist");
    const auto checkMeleeBlocker = [&](GameInput rockets, GameInput blocked,
        const char* description) {
        FirstPersonGame game(GameConfig{}, {0.0f, 5.85f, 0.0f},
            std::vector<FirstPersonTarget>{}, config);
        game.EnableUltimate(true);
        game.Update(kStep, rockets, 0.0f, 0.0f);
        for (int frame = 0; frame < 40; ++frame)
            game.Update(kStep, blocked, 0.0f, 0.0f);
        const bool heldCharges = game.GetUltimateState() == UltimateState::Idle &&
            game.GetLeftArm().GetState() == PunchArmState::Charged &&
            game.GetRightArm().GetState() == PunchArmState::Charged &&
            game.GetLeftArm().GetAttackType() == PunchArmAttackType::RocketPunch &&
            game.GetRightArm().GetAttackType() == PunchArmAttackType::RocketPunch &&
            !game.GetEvents().ultimateLaunched;
        game.Update(kStep, rockets, 0.0f, 0.0f);
        const bool resumed = game.GetUltimateState() == UltimateState::Forming;
        game.Update(kStep, blocked, 0.0f, 0.0f);
        const bool canceled = game.GetUltimateState() == UltimateState::Idle &&
            game.GetLeftArm().GetState() == PunchArmState::Charged &&
            game.GetRightArm().GetState() == PunchArmState::Charged;
        game.Update(kStep, rockets, 0.0f, 0.0f);
        return Expect(heldCharges && resumed && canceled &&
            game.GetUltimateState() == UltimateState::Forming, description);
    };
    GameInput blockedRockets = bothRockets;
    blockedRockets.shiftDown = true;
    success &= checkMeleeBlocker(bothRockets, blockedRockets,
        "Shift holds two charged Rockets apart until released");
    blockedRockets = bothRockets;
    blockedRockets.leftPunchKeyDown = true;
    success &= checkMeleeBlocker(bothRockets, blockedRockets,
        "Left melee input holds two charged Rockets apart until released");
    blockedRockets = bothRockets;
    blockedRockets.rightPunchKeyDown = true;
    success &= checkMeleeBlocker(bothRockets, blockedRockets,
        "Right melee input holds two charged Rockets apart until released");
    GameInput gamepadRockets{};
    gamepadRockets.leftGamepadRocketDown = true;
    gamepadRockets.rightGamepadRocketDown = true;
    GameInput gamepadBlocked = gamepadRockets;
    gamepadBlocked.leftPunchKeyDown = true;
    success &= checkMeleeBlocker(gamepadRockets, gamepadBlocked,
        "A gamepad trigger holds two charged Rockets apart until released");
    ultimateGame.Update(kStep, {}, 0.0f, 0.0f);
    success &= Expect(ultimateGame.IsUltimateDamageActiveThisFrame() &&
        ultimateGame.GetUltimatePosition().z >
            ultimateGame.GetPreviousUltimatePosition().z,
        "Ultimate exposes a forward swept collision segment");
    for (int frame = 0; frame < 20; ++frame)
        ultimateGame.Update(kStep, {}, 0.0f, 0.0f);
    success &= Expect(!ultimateGame.IsSystemOffline(),
        "Ultimate recoil precedes the original system shutdown");
    bool sawShutdownEvent = false;
    for (int frame = 0; frame < 25; ++frame) {
        ultimateGame.Update(kStep, {}, 0.0f, 0.0f);
        sawShutdownEvent |= ultimateGame.GetEvents().systemOfflineStarted;
    }
    success &= Expect(sawShutdownEvent && ultimateGame.IsSystemOffline(),
        "Ultimate emits one system shutdown after recoil");
    const float ultimateOfflineYaw = ultimateGame.GetPlayer().GetBodyYaw();
    ultimateGame.Update(kStep, {}, 700.0f, 0.0f);
    success &= Expect(ultimateGame.IsSystemOffline() &&
        std::abs(ultimateGame.GetPlayer().GetBodyYaw() -
            ultimateOfflineYaw) < 0.0001f,
        "Ultimate shutdown does not rotate the robot with the camera");
    bool sawUltimateSplit = false;
    bool sawUltimateShutdown = false;
    bool sawUltimateReturn = false;
    bool ultimateYawStayedStill = true;
    for (int frame = 0; frame < 720 &&
            ultimateGame.GetUltimateState() != UltimateState::Idle; ++frame) {
        ultimateGame.Update(kStep, {}, 0.0f, 0.0f);
        if (!sawUltimateSplit &&
            ultimateGame.GetUltimateState() == UltimateState::Returning) {
            sawUltimateSplit = true;
            const Vector3& leftFist = ultimateGame.GetLeftArm().GetFistPosition();
            const Vector3& rightFist = ultimateGame.GetRightArm().GetFistPosition();
            success &= Expect(leftFist.x < rightFist.x,
                "Ultimate splits into independent left and right fists");
        }
        sawUltimateShutdown |= ultimateGame.IsSystemOffline();
        sawUltimateReturn |= ultimateGame.GetEvents().ultimateReturned;
        if (ultimateGame.IsSystemOffline())
            ultimateYawStayedStill &= std::abs(
                ultimateGame.GetPlayer().GetBodyYaw() -
                ultimateOfflineYaw) < 0.0001f;
    }
    success &= Expect(sawUltimateSplit && sawUltimateShutdown &&
        ultimateYawStayedStill &&
        sawUltimateReturn && ultimateGame.GetUltimateState() == UltimateState::Idle &&
        ultimateGame.GetLeftArm().GetState() == PunchArmState::Ready &&
        ultimateGame.GetRightArm().GetState() == PunchArmState::Ready,
        "Ultimate returns both fists and finishes system offline recovery");
    const float yawBeforeRestartTurn = ultimateGame.GetPlayer().GetBodyYaw();
    ultimateGame.Update(kStep, {}, 0.0f, 0.0f);
    const float restartTurn = std::abs(
        ultimateGame.GetPlayer().GetBodyYaw() - yawBeforeRestartTurn);
    success &= Expect(restartTurn > 0.0001f && restartTurn < 0.2f,
        "Ultimate restart resumes gradual body turning toward the view");

    ModelScene scene;
    scene.models.clear();
    scene.models.push_back({});
    scene.models.back().id = "left_upper_arm";
    scene.models.push_back({});
    scene.models.back().id = "right_upper_arm";
    FirstPersonScenePresenter presenter(scene);
    presenter.Sync(game);
    const ModelInstance* upperArm = FindModelById(presenter.GetScene(), "left_upper_arm");
    success &= Expect(upperArm != nullptr && std::isfinite(upperArm->position.x) &&
        std::isfinite(upperArm->initialXDegrees) && upperArm->scale > 0.0f,
        "Presenter supplies a valid original upper-arm pose");

    if (success) {
        std::puts("PASS: player combat config, damage, moving collision, arms and presentation");
    }
    return success ? 0 : 1;
}
