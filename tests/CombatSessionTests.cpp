#include "Data/BattleCombatConfig.h"
#include "Game/FirstPersonGame.h"
#include "Gameplay/Combat/CombatSession.h"
#include "Gameplay/Combat/BattleProjectileMotion.h"
#include "Gameplay/Combat/PlayerAudioEvents.h"
#include "Gameplay/Combat/EncounterConfig.h"
#include "Gameplay/Player/FirstPersonTuning.h"
#include "Input/FixedStepInputBuffer.h"
#include "Platform/FixedStepClock.h"
#include "World/DefenseLayout.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

namespace {
constexpr float kStep = 1.0f / 60.0f;

struct Snapshot {
    Vector3 position{};
    std::size_t enemyCount = 0;
    int wave = 0;
};

struct BodyCollisionSnapshot {
    Vector3 player{};
    Vector3 enemy{};
    bool approached = false;
    bool separated = true;
};

BodyCollisionSnapshot SimulateBodyCollision(int renderedFps,
    BattleCombatConfig combat) {
    combat.enemy.missileInitialFireDelay = 1000.0f;
    combat.enemy.missileFireCooldown = 1000.0f;
    FirstPersonGame player(GameConfig{}, {0.0f, 5.85f, 34.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession session(BattlePreviewKind::Practice, player, {}, combat);
    FixedStepClock clock;
    BodyCollisionSnapshot result;
    bool spawned = false;
    for (int frame = 0; frame < renderedFps * 18; ++frame) {
        const int steps = clock.Advance(1.0 / renderedFps);
        for (int step = 0; step < steps; ++step) {
            GameInput input{};
            if (!spawned) {
                input.practiceCommand = PracticeCommand::MissileUnit;
                spawned = true;
            }
            if (!session.GetEnemies().empty()) {
                const Vector3& enemy = session.GetEnemies().front().position;
                const Vector3& current = player.GetPlayer().GetPosition();
                input.moveX = std::clamp((enemy.x - current.x) * 2.0f,
                    -1.0f, 1.0f);
                input.moveY = -std::clamp((enemy.z - current.z) * 2.0f,
                    -1.0f, 1.0f);
            }
            session.Update(kStep, input, 0.0f, 0.0f);
            if (session.GetEnemies().empty()) continue;
            const BattleEnemy& enemy = session.GetEnemies().front();
            Vector3 center = player.GetPlayer().GetPosition();
            center.y += FirstPersonTuning::kPlayerColliderCenterHeight;
            const float dx = center.x - enemy.position.x;
            const float dy = center.y - enemy.position.y;
            const float dz = center.z - enemy.position.z;
            const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
            const float sum = FirstPersonTuning::kPlayerColliderRadius +
                combat.enemy.radius;
            result.separated &= distance + 0.02f >= sum;
            result.approached |= distance < sum + 0.35f;
            result.player = player.GetPlayer().GetPosition();
            result.enemy = enemy.position;
        }
    }
    return result;
}

bool CheckSpawnRetry(BattleCombatConfig combat) {
    combat.enemy.deploymentMinimumX = -0.1f;
    combat.enemy.deploymentMaximumX = 0.1f;
    combat.enemy.deploymentMinimumZ = 30.0f;
    combat.enemy.deploymentMaximumZ = 30.1f;
    combat.enemy.dropInitialSpeed = 0.001f;
    combat.enemy.dropAcceleration = 0.001f;
    combat.enemy.dropMaximumSpeed = 0.001f;
    combat.enemy.missileInitialFireDelay = 1000.0f;
    BattleWave wave;
    wave.id = "spawn-retry";
    wave.maximumActive = 2;
    wave.maximumActiveByType = {2, 0, 0};
    wave.initialSpawnInterval = kStep;
    wave.spawns = {{BattleEnemyType::MissileUnit, 2, 2, 2}};
    EncounterConfig encounter{{wave}};
    FirstPersonGame player(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession session(BattlePreviewKind::Day1, player,
        encounter, combat);
    session.Start(true);
    for (int tick = 0; tick < 15; ++tick)
        session.Update(kStep, {}, 0.0f, 0.0f);
    if (session.GetEnemies().size() != 1 ||
        session.GetDirector().GetSpawnedCount(BattleEnemyType::MissileUnit) != 1)
        return false;
    const std::string id = session.GetEnemies().front().id;
    if (!session.ApplyTargetDamage(id, 1)) return false;
    session.Update(kStep, {}, 0.0f, 0.0f);
    return session.GetDirector().GetSpawnedCount(
        BattleEnemyType::MissileUnit) == 2;
}

bool CheckBossBodyAndTarget(BattleCombatConfig combat) {
    combat.boss.idleDecisionInterval = 1000.0f;
    combat.boss.crystalSpikeInitialDelay = 1000.0f;
    combat.boss.crystalCubeInitialDelay = 1000.0f;
    FirstPersonGame player(GameConfig{}, {0.0f, 5.85f, 34.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession session(BattlePreviewKind::Practice, player, {}, combat);
    bool approached = false;
    for (int tick = 0; tick < 240; ++tick) {
        GameInput input{};
        if (tick == 0) input.practiceCommand = PracticeCommand::BossSpawn;
        session.Update(kStep, input, 0.0f, 0.0f);
        const BattleBoss* boss = session.GetBoss();
        if (!boss) return false;
        Vector3 center = player.GetPlayer().GetPosition();
        center.y += FirstPersonTuning::kPlayerColliderCenterHeight;
        const Vector3& position = boss->GetPosition();
        const float distance = std::sqrt(
            (center.x - position.x) * (center.x - position.x) +
            (center.y - position.y) * (center.y - position.y) +
            (center.z - position.z) * (center.z - position.z));
        const float combined = FirstPersonTuning::kPlayerColliderRadius +
            combat.boss.coreRadius;
        if (distance + 0.02f < combined) return false;
        approached |= distance < combined + 0.35f;
        const auto target = std::find_if(player.GetTargets().begin(),
            player.GetTargets().end(), [](const FirstPersonTarget& value) {
                return value.id == "target_boss_core";
            });
        if (target == player.GetTargets().end() ||
            std::abs(target->position.x - position.x) > 0.001f ||
            std::abs(target->position.z - position.z) > 0.001f) return false;
    }
    return approached;
}

bool CheckPracticeUltimateTargets(BattleCombatConfig combat) {
    PlayerCombatConfig playerCombat{};
    playerCombat.ultimateSpeed = 1500.0f;
    playerCombat.ultimateRadius = 1.0f;
    const std::vector<FirstPersonTarget> targets{
        {"target_practice_near", {0.0f, 4.55f, 8.0f}},
        {"target_practice_far", {0.0f, 4.55f, 16.0f}},
        {"target_practice_off_route", {6.0f, 4.55f, 8.0f}},
        {"target_practice_projectile", {0.0f, 4.55f, 12.0f}, 1,
            {}, false, 1.25f, 1.0f, TargetDisplayKind::Projectile}
    };
    FirstPersonGame player(GameConfig{}, {0.0f, 5.85f, 0.0f},
        targets, playerCombat);
    CombatSession session(BattlePreviewKind::Practice, player, {}, combat);
    GameInput charge{};
    charge.leftMouseDown = charge.rightMouseDown = true;
    for (int tick = 0; tick < 400 &&
            player.GetUltimateState() != UltimateState::Ready; ++tick) {
        session.Update(kStep, charge, 0.0f, 0.0f);
    }
    if (player.GetUltimateState() != UltimateState::Ready) return false;
    session.Update(kStep, {}, 0.0f, 0.0f);
    if (!player.GetEvents().ultimateLaunched) return false;
    session.Update(kStep, {}, 0.0f, 0.0f);
    const auto& events = player.GetEvents();
    const auto& updated = player.GetTargets();
    const auto audioEvents = BuildPlayerAudioEvents(events, updated, true);
    const auto hitPoints = [&](std::string_view id) {
        const auto found = std::find_if(updated.begin(), updated.end(),
            [&](const FirstPersonTarget& target) { return target.id == id; });
        return found == updated.end() ? -1 : found->hitPoints;
    };
    if (hitPoints("target_practice_near") != 0 ||
        hitPoints("target_practice_far") != 0 ||
        hitPoints("target_practice_off_route") != 1 ||
        hitPoints("target_practice_projectile") != 1 ||
        events.ultimateTargetHits.size() != 2 ||
        events.destroyedTargetIds.size() != 2 ||
        std::count(audioEvents.begin(), audioEvents.end(),
            BattleFeedbackEvent::RocketImpact) != 2) return false;
    session.Update(kStep, {}, 0.0f, 0.0f);
    if (!player.GetEvents().ultimateTargetHits.empty()) return false;
    GameInput reset{};
    reset.resetTarget.pressed = true;
    player.Update(kStep, reset, 0.0f, 0.0f);
    session.Reset();
    return hitPoints("target_practice_near") == 1 &&
        hitPoints("target_practice_far") == 1;
}

bool CheckTutorialPracticeTargetLayout(BattleCombatConfig combat) {
    FirstPersonGame player(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession session(BattlePreviewKind::Practice, player, {}, combat);
    const std::vector<Vector3> positions{
        {-4.0f, 4.55f, 8.0f}, {4.0f, 4.55f, 8.0f},
        {-8.0f, 4.55f, 16.0f}, {8.0f, 4.55f, 16.0f},
        {-12.0f, 4.55f, 24.0f}, {12.0f, 4.55f, 24.0f}
    };
    for (std::size_t index = 0; index < positions.size(); ++index) {
        if (!player.SpawnTarget({"target_tutorial_" + std::to_string(index),
                positions[index]})) return false;
    }
    GameInput charge{};
    charge.leftMouseDown = charge.rightMouseDown = true;
    for (int tick = 0; tick < 400 &&
            player.GetUltimateState() != UltimateState::Ready; ++tick) {
        session.Update(kStep, charge, 0.0f, 0.0f);
    }
    if (player.GetUltimateState() != UltimateState::Ready) return false;
    session.Update(kStep, {}, 0.0f, 0.0f);
    int destroyed = 0;
    for (int tick = 0; tick < 120; ++tick) {
        session.Update(kStep, {}, 0.0f, 0.0f);
        destroyed = static_cast<int>(std::count_if(player.GetTargets().begin(),
            player.GetTargets().end(), [](const FirstPersonTarget& target) {
                return target.hitPoints == 0;
            }));
        if (destroyed >= 2) break;
    }
    return destroyed >= 2;
}

struct CrystalSnapshot {
    bool hasSpike = false;
    bool hasCube = false;
    Vector3 spikePosition{};
    Vector3 cubePosition{};
};

CrystalSnapshot SimulateCrystals(int renderedFps,
    BattleCombatConfig combat) {
    combat.boss.idleDecisionInterval = 100.0f;
    combat.boss.crystalSpikeInitialDelay = 0.05f;
    combat.boss.crystalSpikeInterval = 100.0f;
    combat.boss.crystalCubeInitialDelay = 0.05f;
    combat.boss.crystalCubeInterval = 100.0f;
    FirstPersonGame player(GameConfig{}, {20.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession session(BattlePreviewKind::Boss, player, {}, combat);
    session.Start(true);
    FixedStepClock clock;
    for (int frame = 0; frame < renderedFps * 3; ++frame) {
        const int steps = clock.Advance(1.0 / renderedFps);
        for (int step = 0; step < steps; ++step)
            session.Update(kStep, {}, 0.0f, 0.0f);
    }
    CrystalSnapshot result;
    for (const BattleProjectile& projectile : session.GetProjectiles()) {
        if (projectile.type == BattleProjectileType::CrystalSpike) {
            result.hasSpike = true;
            result.spikePosition = projectile.position;
        } else if (projectile.type == BattleProjectileType::CrystalCube) {
            result.hasCube = true;
            result.cubePosition = projectile.position;
        }
    }
    return result;
}

Snapshot Simulate(int fps, const EncounterConfig& encounter,
    const BattleCombatConfig& combat) {
    FirstPersonGame player(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession session(BattlePreviewKind::Day1, player, encounter, combat);
    session.Start(true);
    FixedStepClock clock;
    FixedStepInputBuffer buffer;
    for (int frame = 0; frame < fps * 2; ++frame) {
        buffer.QueueFrame({}, 0.0f, 0.0f);
        const int steps = clock.Advance(1.0 / fps);
        for (int step = 0; step < steps; ++step) {
            const SimulationStepInput input = buffer.ConsumeStep(steps - step);
            session.Update(kStep, input.game, input.mouseDeltaX,
                input.mouseDeltaY);
        }
    }
    Snapshot result;
    result.enemyCount = session.GetEnemies().size();
    result.wave = session.GetWaveIndex();
    if (!session.GetEnemies().empty()) {
        result.position = session.GetEnemies().front().position;
    }
    return result;
}

bool DefeatPracticeEnemyWithInput(int renderedFps,
    const BattleCombatConfig& combat) {
    FirstPersonGame player(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession session(BattlePreviewKind::Practice, player, {}, combat);
    FixedStepClock clock;
    int tick = 0;
    for (int frame = 0; frame < renderedFps * 25; ++frame) {
        const int steps = clock.Advance(1.0 / renderedFps);
        for (int index = 0; index < steps; ++index, ++tick) {
            GameInput input{};
            float mouseX = 0.0f;
            if (tick == 0) input.practiceCommand = PracticeCommand::MissileUnit;
            if (!session.GetEnemies().empty()) {
                const BattleEnemy& enemy = session.GetEnemies().front();
                if (enemy.deployed && !enemy.defeated) {
                    const Vector3 origin = player.GetPlayer().GetPosition();
                    const float dx = enemy.position.x - origin.x;
                    const float dz = enemy.position.z - origin.z;
                    const float distance = std::hypot(dx, dz);
                    const float yaw = std::atan2(dx, dz) +
                        std::atan2(FirstPersonTuning::kShoulderHalfWidth,
                            std::max(1.0f, distance - 4.0f));
                    const float cameraError = std::remainder(yaw -
                        player.GetCamera().GetYaw(), 6.283185307f);
                    mouseX = std::clamp(cameraError /
                        FirstPersonTuning::kMouseLookSensitivity,
                        -75.0f, 75.0f);
                    const float bodyError = std::abs(std::remainder(yaw -
                        player.GetPlayer().GetBodyYaw(), 6.283185307f));
                    const PunchArmState arm = player.GetLeftArm().GetState();
                    if (bodyError < 0.055f &&
                        (arm == PunchArmState::Ready ||
                            arm == PunchArmState::Charging)) {
                        input.leftMouseDown = true;
                    }
                }
            }
            session.Update(kStep, input, mouseX, 0.0f);
            if (!session.GetEnemies().empty() &&
                session.GetEnemies().front().defeated) {
                return session.GetPhase() == BattlePhase::Ready;
            }
        }
    }
    return false;
}

int CountTakeoffTicks(BattleCombatConfig combat, PracticeCommand command) {
    combat.enemy.missileInitialFireDelay = 1000.0f;
    combat.enemy.bomberInitialFireDelay = 1000.0f;
    FirstPersonGame player(GameConfig{},
        {20.0f, combat.combatAltitudeOffset + 4.15f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession session(BattlePreviewKind::Practice, player, {}, combat);
    GameInput spawn{};
    spawn.practiceCommand = command;
    session.Update(kStep, spawn, 0.0f, 0.0f);
    int takingOffTicks = 0;
    bool started = false;
    for (int tick = 0; tick < 1200; ++tick) {
        session.Update(kStep, {}, 0.0f, 0.0f);
        if (session.GetEnemies().empty()) return -1;
        const BattleEnemy& enemy = session.GetEnemies().front();
        if (enemy.deploymentState == BattleEnemy::DeploymentState::TakingOff)
            started = true;
        if (started) ++takingOffTicks;
        if (enemy.deployed)
            return std::abs(enemy.position.y - enemy.combatHeight) < 0.0001f
                ? takingOffTicks : -1;
    }
    return -1;
}

bool VerifyRaisedBaseContact(BattleCombatConfig combat, PracticeCommand attack,
    bool shouldHit, bool mustCrossOldLimit) {
    combat.enemy.generatorHitPoints = 1;
    combat.enemy.combatHeightMinimum = combat.enemy.combatHeightMaximum;
    combat.enemy.bomberInitialFireDelay = 0.0f;
    combat.enemy.bomberFireCooldown = 100.0f;
    combat.enemy.bomberMinimumMoveSpeed = 0.001f;
    combat.enemy.bomberMaximumMoveSpeed = 0.001f;
    combat.projectile.bombOscillationAmplitude = 0.0f;
    if (attack == PracticeCommand::Bomber) {
        // The first practice Bomber uses lane zero. One path grazes the Base
        // at maximum flight height, the other passes outside its sphere.
        combat.enemy.deploymentMinimumX = shouldHit ? -5.5f : -21.0f;
        combat.enemy.deploymentMaximumX = shouldHit ? -2.0f : -15.0f;
    }
    FirstPersonGame player(GameConfig{},
        {20.0f, combat.combatAltitudeOffset + 4.15f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession session(BattlePreviewKind::Practice, player, {}, combat);
    GameInput missile{};
    missile.practiceCommand = PracticeCommand::SingleMissile;
    session.Update(kStep, missile, 0.0f, 0.0f);
    for (int tick = 0; tick < 800 && session.GetDefenseState() !=
            DefenseState::BaseExposed; ++tick) {
        session.Update(kStep, {}, 0.0f, 0.0f);
        if (session.GetBaseHitPoints() != combat.enemy.baseHitPoints) return false;
    }
    if (session.GetDefenseState() != DefenseState::BaseExposed) return false;

    GameInput fire{};
    fire.practiceCommand = attack;
    session.Update(kStep, fire, 0.0f, 0.0f);
    bool sawProjectile = false;
    bool crossedOldLimit = false;
    for (int tick = 0; tick < 1600; ++tick) {
        for (const BattleProjectile& projectile : session.GetProjectiles()) {
            sawProjectile = true;
            crossedOldLimit |= projectile.position.z < -26.0f;
        }
        if (sawProjectile && session.GetProjectiles().empty()) {
            const int expectedHp = shouldHit ? combat.enemy.baseHitPoints - 1
                                             : combat.enemy.baseHitPoints;
            return session.GetBaseHitPoints() == expectedHp &&
                (!mustCrossOldLimit || crossedOldLimit);
        }
        session.Update(kStep, {}, 0.0f, 0.0f);
    }
    return false;
}
}

int main(int argc, char** argv) {
    if (argc != 2) {
        return 1;
    }
    if (BattleProjectileName(BattleProjectileType::BaseAttackMissile) !=
            "Base-Attack Missile" ||
        BattleProjectileCode(BattleProjectileType::WeavingBomb) != "WB" ||
        BattleProjectileCode(BattleProjectileType::MechAttackMissile) != "MAM" ||
        BattleProjectileCode(BattleProjectileType::StraightLineMissile) != "SLM" ||
        BattleProjectileCode(BattleProjectileType::WeavingBaseAttackBomb) != "WBB" ||
        BattleProjectileCode(BattleProjectileType::EvasiveBomb) != "EB" ||
        ProjectileFlightRuleFor(BattleProjectileType::StraightLineMissile) !=
            ProjectileFlightRule::StraightLine ||
        ProjectileFlightRuleFor(BattleProjectileType::CrystalSpike) !=
            ProjectileFlightRule::StraightLine ||
        ProjectileFlightRuleFor(BattleProjectileType::WeavingBaseAttackBomb) !=
            ProjectileFlightRule::Weaving ||
        ProjectileFlightRuleFor(BattleProjectileType::CrystalCube) !=
            ProjectileFlightRule::Weaving) {
        std::puts("FAIL: projectile type registry");
        return 1;
    }
    const std::filesystem::path directory = argv[1];
    EncounterConfig day1;
    EncounterConfig day2;
    BattleCombatConfig combat;
    std::string error;
    if (!LoadEncounterConfig(directory / "day1-encounter.cfg", day1, error) ||
        !LoadEncounterConfig(directory / "day2-encounter.cfg", day2, error) ||
        !LoadBattleCombatConfig(directory, combat, error)) {
        std::printf("FAIL: %s\n", error.c_str());
        return 1;
    }
    if (combat.enemy.generatorHitPoints != 14 ||
        combat.enemy.day2GeneratorHitPoints != 14 ||
        combat.enemy.baseHitPoints != 1) {
        std::puts("FAIL: shipping Base durability must total 15 HP in every mode");
        return 1;
    }
    BattleCombatConfig raisedBaseCombat;
    BattleCombatConfig highBaseCombat;
    if (!LoadBattleCombatConfig(directory, raisedBaseCombat, error, 5.0f) ||
        !LoadBattleCombatConfig(directory, highBaseCombat, error, 10.0f) ||
        !VerifyRaisedBaseContact(raisedBaseCombat, PracticeCommand::SingleMissile,
            true, false) ||
        !VerifyRaisedBaseContact(highBaseCombat, PracticeCommand::SingleMissile,
            true, false) ||
        !VerifyRaisedBaseContact(highBaseCombat, PracticeCommand::Bomber,
            true, true) ||
        !VerifyRaisedBaseContact(highBaseCombat, PracticeCommand::Bomber,
            false, true)) {
        std::puts("FAIL: raised Base projectile coverage, rear cutoff or off-lane miss");
        return 1;
    }
    BattleCombatConfig lowerCombat;
    BattleCombatConfig higherCombat;
    BattleCombatConfig testCombat;
    if (!LoadBattleCombatConfig(directory, lowerCombat, error, 0.0f) ||
        !LoadBattleCombatConfig(directory, higherCombat, error, 3.0f) ||
        !LoadBattleCombatConfig(directory, testCombat, error, 10.0f) ||
        combat.enemy.dropStartHeight != 37.7f ||
        std::abs(lowerCombat.enemy.dropStartHeight - 36.0f) > 0.0001f ||
        std::abs(higherCombat.enemy.dropStartHeight - 39.0f) > 0.0001f ||
        std::abs(higherCombat.enemy.combatHeightMinimum - 5.5f) > 0.0001f ||
        std::abs(higherCombat.enemy.combatHeightMaximum - 6.4f) > 0.0001f ||
        std::abs(higherCombat.enemy.chargeCombatHeight - 5.85f) > 0.0001f ||
        std::abs(higherCombat.boss.hoverHeight - 5.85f) > 0.0001f ||
        std::abs(higherCombat.boss.entranceSpawnHeight - 37.85f) > 0.0001f ||
        std::abs(higherCombat.boss.crystalExitWorldY - 36.3f) > 0.0001f ||
        std::abs(testCombat.enemy.combatHeightMinimum - 12.5f) > 0.0001f ||
        std::abs(testCombat.boss.hoverHeight - 12.85f) > 0.0001f ||
        std::abs(DefenseLayout::GeneratorPosition(10.0f).y - 12.95f) >
            0.0001f ||
        DefenseLayout::GeneratorPosition(3.0f).y != 5.95f ||
        DefenseLayout::kWallMaximumY != 12.0f ||
        std::abs(DefenseLayout::WallMaximumY(0.0f) - 10.3f) > 0.0001f ||
        std::abs(DefenseLayout::WallMaximumY(3.0f) - 13.3f) > 0.0001f ||
        std::abs(DefenseLayout::WallMaximumY(10.0f) - 20.3f) > 0.0001f) {
        std::puts("FAIL: combat altitude must move the airborne layer only");
        return 1;
    }
    FirstPersonGame lowerPlayer(GameConfig{}, {0.0f, 4.15f, 0.0f},
        std::vector<FirstPersonTarget>{});
    FirstPersonGame higherPlayer(GameConfig{}, {0.0f, 7.15f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession lowerPractice(BattlePreviewKind::Practice, lowerPlayer,
        {}, lowerCombat);
    CombatSession higherPractice(BattlePreviewKind::Practice, higherPlayer,
        {}, higherCombat);
    const auto generatorHitboxY = [](const CombatSession& session) {
        for (const BattleHitbox& hitbox : session.GetHitboxes()) {
            if (hitbox.kind == BattleHitboxKind::DefenseGenerator)
                return hitbox.center.y;
        }
        return -1.0f;
    };
    if (lowerPlayer.GetPlayer().GetPosition().y != 0.0f ||
        higherPlayer.GetPlayer().GetPosition().y != 3.0f ||
        std::abs(generatorHitboxY(lowerPractice) - 2.95f) > 0.0001f ||
        std::abs(generatorHitboxY(higherPractice) - 5.95f) > 0.0001f) {
        std::puts("FAIL: player and generator hitbox must follow combat altitude");
        return 1;
    }
    lowerCombat.enemy.missileTakeoffSpeed = 3.0f;
    lowerCombat.enemy.bomberTakeoffSpeed = 6.0f;
    lowerCombat.enemy.chargeTakeoffSpeed = 9.0f;
    higherCombat.enemy.missileTakeoffSpeed = 3.0f;
    higherCombat.enemy.bomberTakeoffSpeed = 6.0f;
    higherCombat.enemy.chargeTakeoffSpeed = 9.0f;
    testCombat.enemy.missileTakeoffSpeed = 3.0f;
    testCombat.enemy.bomberTakeoffSpeed = 6.0f;
    testCombat.enemy.chargeTakeoffSpeed = 9.0f;
    const int missileTicks = CountTakeoffTicks(lowerCombat,
        PracticeCommand::MissileUnit);
    const int bomberTicks = CountTakeoffTicks(lowerCombat,
        PracticeCommand::Bomber);
    const int chargeTicks = CountTakeoffTicks(lowerCombat,
        PracticeCommand::ChargeUnit);
    if (missileTicks <= bomberTicks || bomberTicks <= chargeTicks ||
        chargeTicks <= 0 ||
        missileTicks != CountTakeoffTicks(higherCombat,
            PracticeCommand::MissileUnit) ||
        bomberTicks != CountTakeoffTicks(higherCombat,
            PracticeCommand::Bomber) ||
        chargeTicks != CountTakeoffTicks(higherCombat,
            PracticeCommand::ChargeUnit) ||
        missileTicks != CountTakeoffTicks(testCombat,
            PracticeCommand::MissileUnit) ||
        bomberTicks != CountTakeoffTicks(testCombat,
            PracticeCommand::Bomber) ||
        chargeTicks != CountTakeoffTicks(testCombat,
            PracticeCommand::ChargeUnit)) {
        std::puts("FAIL: per-type takeoff speed or altitude-independent duration");
        return 1;
    }
    BattleCombatConfig raisedGeneratorCombat = higherCombat;
    raisedGeneratorCombat.enemy.generatorHitPoints = 1;
    FirstPersonGame raisedGeneratorPlayer(GameConfig{},
        {20.0f, 7.15f, 0.0f}, std::vector<FirstPersonTarget>{});
    CombatSession raisedGeneratorSession(BattlePreviewKind::Practice,
        raisedGeneratorPlayer, {}, raisedGeneratorCombat);
    GameInput raisedMissileLine{};
    raisedMissileLine.practiceCommand = PracticeCommand::MissileLine;
    raisedGeneratorSession.Update(kStep, raisedMissileLine, 0.0f, 0.0f);
    for (int step = 0; step < 1200 &&
            raisedGeneratorSession.GetDefenseState() ==
                DefenseState::ShieldActive; ++step)
        raisedGeneratorSession.Update(kStep, {}, 0.0f, 0.0f);
    const auto& raisedShockwave =
        raisedGeneratorSession.GetDefenseShockwave();
    const bool raisedExplosion = std::any_of(
        raisedGeneratorSession.GetVisualEvents().begin(),
        raisedGeneratorSession.GetVisualEvents().end(),
        [](const BattleVisualEvent& visual) {
            return visual.effect == BattleVisualEffect::Explosion &&
                std::abs(visual.position.y - 5.95f) < 0.0001f;
        });
    if (raisedGeneratorSession.GetDefenseState() !=
            DefenseState::ShieldFading || !raisedShockwave.active ||
        std::abs(raisedShockwave.center.y - 5.95f) > 0.0001f ||
        !raisedExplosion) {
        std::puts("FAIL: generator explosion and shockwave must follow combat altitude");
        return 1;
    }
    const auto legacyDirectory =
        std::filesystem::current_path() / "legacy-altitude-test";
    std::filesystem::create_directories(legacyDirectory);
    for (const char* name : {"enemy-combat.cfg", "projectile-combat.cfg",
            "boss-combat.cfg", "unit-collision.cfg"}) {
        std::filesystem::copy_file(directory / name,
            legacyDirectory / name,
            std::filesystem::copy_options::overwrite_existing);
    }
    {
        std::ifstream original(legacyDirectory / "enemy-combat.cfg");
        std::string contents((std::istreambuf_iterator<char>(original)),
            std::istreambuf_iterator<char>());
        const std::size_t marker = contents.find("heightReference relative");
        if (marker != std::string::npos)
            contents.erase(marker, contents.find('\n', marker) - marker + 1);
        std::ofstream legacy(legacyDirectory / "enemy-combat.cfg",
            std::ios::trunc);
        legacy << contents;
    }
    BattleCombatConfig rejected;
    const bool acceptedLegacy = LoadBattleCombatConfig(legacyDirectory,
        rejected, error);
    std::filesystem::remove_all(legacyDirectory);
    if (acceptedLegacy || error.find("heightReference") == std::string::npos) {
        std::puts("FAIL: old absolute-height config must be rejected");
        return 1;
    }
    if (!CheckSpawnRetry(combat)) {
        std::puts("FAIL: blocked spawn must retry when space opens");
        return 1;
    }
    if (!CheckBossBodyAndTarget(combat)) {
        std::puts("FAIL: Boss core must block player and keep target aligned");
        return 1;
    }
    if (!CheckPracticeUltimateTargets(combat)) {
        std::puts("FAIL: input-driven Ultimate must hit practice targets once per launch");
        return 1;
    }
    if (!CheckTutorialPracticeTargetLayout(combat)) {
        std::puts("FAIL: Ultimate must hit the six-target practice layout");
        return 1;
    }
    const auto collision30 = SimulateBodyCollision(30, combat);
    const auto collision60 = SimulateBodyCollision(60, combat);
    const auto collision120 = SimulateBodyCollision(120, combat);
    if (!collision30.approached || !collision30.separated ||
        !collision60.approached || !collision60.separated ||
        !collision120.approached || !collision120.separated ||
        std::abs(collision30.player.x - collision60.player.x) > 0.001f ||
        std::abs(collision120.player.z - collision60.player.z) > 0.001f ||
        std::abs(collision30.enemy.x - collision60.enemy.x) > 0.001f) {
        std::printf("FAIL: input-driven unit collision or fixed-step consistency "
            "30[%d,%d %.3f %.3f %.3f] "
            "60[%d,%d %.3f %.3f %.3f] "
            "120[%d,%d %.3f %.3f %.3f]\n",
            collision30.approached, collision30.separated,
            collision30.player.x, collision30.player.z, collision30.enemy.x,
            collision60.approached, collision60.separated,
            collision60.player.x, collision60.player.z, collision60.enemy.x,
            collision120.approached, collision120.separated,
            collision120.player.x, collision120.player.z, collision120.enemy.x);
        return 1;
    }
    const auto bam = FindBattleProjectileDefinition(
        BattleProjectileType::BaseAttackMissile, combat.projectile);
    const auto wb = FindBattleProjectileDefinition(
        BattleProjectileType::WeavingBomb, combat.projectile);
    const auto wbb = FindBattleProjectileDefinition(
        BattleProjectileType::WeavingBaseAttackBomb, combat.projectile);
    const auto spike = FindBattleProjectileDefinition(
        BattleProjectileType::CrystalSpike, combat.projectile);
    const auto cube = FindBattleProjectileDefinition(
        BattleProjectileType::CrystalCube, combat.projectile);
    if (!bam || !wb || !wbb || !spike || !cube ||
        FindBattleProjectileDefinition(BattleProjectileType::MechAttackMissile,
            combat.projectile) ||
        FindBattleProjectileDefinition(BattleProjectileType::StraightLineMissile,
            combat.projectile) ||
        FindBattleProjectileDefinition(BattleProjectileType::EvasiveBomb,
            combat.projectile) ||
        spike->speed != combat.projectile.crystalSpikeSpeed ||
        spike->radius != combat.projectile.crystalSpikeRadius ||
        cube->speed != combat.projectile.crystalCubeSpeed ||
        cube->radius != combat.projectile.crystalCubeRadius ||
        wbb->speed != wb->speed || wbb->radius != wb->radius ||
        bam->flightRule != ProjectileFlightRule::BaseAttackTurn) {
        std::puts("FAIL: projectile definitions or reserved types");
        return 1;
    }
    const Vector3 launch{8.0f, 5.0f, 18.0f};
    const Vector3 target{0.0f, 4.65f, -16.0f};
    const Vector3 horizontal = DirectionToProjectileTarget(launch, target,
        ProjectileAimPlane::Horizontal);
    const Vector3 full3D = DirectionToProjectileTarget(launch, target,
        ProjectileAimPlane::Full3D);
    const Vector3 forward{3.0f, 4.55f, 10.0f};
    const Vector3 spikePosition = ProjectilePositionForFlight(forward,
        horizontal, 0.5f, 0.0f, *spike);
    const Vector3 cubePosition = ProjectilePositionForFlight(forward,
        horizontal, 0.5f, 0.0f, *cube);
    const Vector3 wbbPosition = ProjectilePositionForFlight(forward,
        horizontal, 0.5f, 0.0f, *wbb);
    if (horizontal.y != 0.0f || full3D.y >= 0.0f ||
        spikePosition.x != forward.x || spikePosition.z != forward.z ||
        std::abs(cubePosition.x - forward.x) < 0.1f ||
        std::abs(wbbPosition.x - forward.x) < 0.1f ||
        std::abs(cubePosition.x - wbbPosition.x) < 0.01f) {
        std::puts("FAIL: shared projectile flight rules or launch directions");
        return 1;
    }
    const CrystalSnapshot crystal30 = SimulateCrystals(30, combat);
    const CrystalSnapshot crystal60 = SimulateCrystals(60, combat);
    const CrystalSnapshot crystal120 = SimulateCrystals(120, combat);
    const auto samePosition = [](const Vector3& left, const Vector3& right) {
        return std::abs(left.x - right.x) < 0.0001f &&
            std::abs(left.y - right.y) < 0.0001f &&
            std::abs(left.z - right.z) < 0.0001f;
    };
    if (!crystal30.hasSpike || !crystal30.hasCube ||
        !crystal60.hasSpike || !crystal60.hasCube ||
        !crystal120.hasSpike || !crystal120.hasCube ||
        !samePosition(crystal30.spikePosition, crystal60.spikePosition) ||
        !samePosition(crystal30.spikePosition, crystal120.spikePosition) ||
        !samePosition(crystal30.cubePosition, crystal60.cubePosition) ||
        !samePosition(crystal30.cubePosition, crystal120.cubePosition)) {
        std::puts("FAIL: crystal flight changed with render frame rate");
        return 1;
    }
    FirstPersonEvents simultaneous{};
    simultaneous.leftPunchBegan = simultaneous.rightPunchBegan = true;
    simultaneous.leftRocketReconnected =
        simultaneous.rightRocketReconnected = true;
    simultaneous.targetHits = {
        {"static_a", PunchArmSide::Left, PunchArmAttackType::Punch},
        {"static_b", PunchArmSide::Right, PunchArmAttackType::RocketPunch},
        {"enemy", PunchArmSide::Left, PunchArmAttackType::Punch}};
    const std::vector<FirstPersonTarget> audioTargets{
        {"static_a"}, {"static_b"},
        {"enemy", {}, 1, {}, false, 1.25f, 1.0f,
            TargetDisplayKind::Enemy}};
    const auto playerCues = BuildPlayerAudioEvents(simultaneous,
        audioTargets, true);
    if (std::count(playerCues.begin(), playerCues.end(),
            BattleFeedbackEvent::PunchSwing) != 2 ||
        std::count(playerCues.begin(), playerCues.end(),
            BattleFeedbackEvent::RocketReconnect) != 2 ||
        std::count(playerCues.begin(), playerCues.end(),
            BattleFeedbackEvent::PunchImpact) != 1 ||
        std::count(playerCues.begin(), playerCues.end(),
            BattleFeedbackEvent::RocketImpact) != 1) {
        std::puts("FAIL: player audio merged arms or replayed battle hit cues");
        return 1;
    }
    BattleCombatConfig groupedCombat = combat;
    groupedCombat.enemy.deploymentMinimumX = -1.4f;
    groupedCombat.enemy.deploymentMaximumX = 1.4f;
    groupedCombat.enemy.deploymentMinimumZ = 12.0f;
    groupedCombat.enemy.deploymentMaximumZ = 12.01f;
    groupedCombat.enemy.missileInitialFireDelay = 1000.0f;
    PlayerCombatConfig groupedPlayerCombat{};
    groupedPlayerCombat.ultimateRadius = 30.0f;
    FirstPersonGame groupedPlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{}, groupedPlayerCombat);
    CombatSession groupedSession(BattlePreviewKind::Practice,
        groupedPlayer, {}, groupedCombat);
    GameInput groupedInput{};
    groupedInput.practiceCommand = PracticeCommand::MissileUnits;
    groupedSession.Update(kStep, groupedInput, 0.0f, 0.0f);
    for (int tick = 0; tick < 300; ++tick)
        groupedSession.Update(kStep, {}, 0.0f, 0.0f);
    groupedInput = {};
    groupedInput.leftMouseDown = groupedInput.rightMouseDown = true;
    for (int tick = 0; tick < 400 &&
            groupedPlayer.GetUltimateState() != UltimateState::Ready; ++tick)
        groupedSession.Update(kStep, groupedInput, 0.0f, 0.0f);
    const bool ultimateReady = groupedPlayer.GetUltimateState() ==
        UltimateState::Ready;
    bool groupedDefeat = false;
    for (int tick = 0; tick < 180 && ultimateReady && !groupedDefeat;
        ++tick) {
        int defeatedBefore = static_cast<int>(std::count_if(
            groupedSession.GetEnemies().begin(),
            groupedSession.GetEnemies().end(),
            [](const BattleEnemy& enemy) { return enemy.defeated; }));
        groupedSession.Update(kStep, {}, 0.0f, 0.0f);
        const int defeatedAfter = static_cast<int>(std::count_if(
            groupedSession.GetEnemies().begin(),
            groupedSession.GetEnemies().end(),
            [](const BattleEnemy& enemy) { return enemy.defeated; }));
        if (defeatedAfter - defeatedBefore >= 2) {
            groupedDefeat = std::count(
                groupedSession.GetFeedbackEvents().begin(),
                groupedSession.GetFeedbackEvents().end(),
                BattleFeedbackEvent::EnemyDefeated) == 1;
        }
    }
    if (!ultimateReady || !groupedDefeat) {
        std::puts("FAIL: grouped Ultimate defeats require one sound per tick");
        return 1;
    }
    const auto defeatCheck = [&](BattleAttackType type,
        const Vector3& previous, const Vector3& current,
        const Vector3& expected) {
        FirstPersonGame testPlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
            std::vector<FirstPersonTarget>{});
        CombatSession testSession(BattlePreviewKind::MissileUnit,
            testPlayer, {}, combat);
        testSession.Start(true);
        const std::string id = testSession.GetEnemies().front().id;
        if (!testSession.ApplyTargetDamage(id, 1,
                {type, previous, current})) return false;
        const BattleEnemy& enemy = testSession.GetEnemies().front();
        const bool initial = enemy.defeated &&
            std::abs(enemy.defeatVelocity.x - expected.x) < 0.001f &&
            std::abs(enemy.defeatVelocity.y - expected.y) < 0.001f &&
            std::abs(enemy.defeatVelocity.z - expected.z) < 0.001f &&
            std::count(testSession.GetFeedbackEvents().begin(),
                testSession.GetFeedbackEvents().end(),
                BattleFeedbackEvent::EnemyDefeated) ==
                (type == BattleAttackType::Ultimate ? 0 : 1) &&
            std::count(testSession.GetFeedbackEvents().begin(),
                testSession.GetFeedbackEvents().end(),
                BattleFeedbackEvent::PunchImpact) == 0 &&
            !testSession.ApplyTargetDamage(id, 1,
                {type, previous, current});
        testSession.Update(kStep, {}, 0.0f, 0.0f);
        const BattleEnemy& flying = testSession.GetEnemies().front();
        const bool advanced = flying.position.x != flying.previousPosition.x ||
            flying.position.z != flying.previousPosition.z;
        const bool rotation = flying.defeatRotation.x > 0.0f &&
            flying.defeatRotation.z > 0.0f;
        testSession.Reset();
        return initial && advanced && rotation &&
            testSession.GetEnemies().empty();
    };
    if (!defeatCheck(BattleAttackType::Punch, {0, 0, 0}, {1, 0, 0},
            {13, 11, 0}) ||
        !defeatCheck(BattleAttackType::RocketPunch, {0, 0, 0},
            {0, 0, -1}, {0, 11, -26}) ||
        !defeatCheck(BattleAttackType::Ultimate, {0, 0, 0},
            {0, 0, 1}, {0, 11, 40})) {
        std::puts("FAIL: attack-directed defeat launch, rotation or reset");
        return 1;
    }
    const Snapshot a = Simulate(30, day1, combat);
    const Snapshot b = Simulate(60, day1, combat);
    const Snapshot c = Simulate(120, day1, combat);
    if (a.enemyCount != b.enemyCount || b.enemyCount != c.enemyCount ||
        a.wave != b.wave || b.wave != c.wave ||
        std::abs(a.position.y - b.position.y) > 0.0001f ||
        std::abs(b.position.y - c.position.y) > 0.0001f) {
        std::puts("FAIL: battle state differs at 30/60/120 rendered FPS");
        return 1;
    }
    FirstPersonGame player(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession session(BattlePreviewKind::Day1, player, day1, combat);
    session.Start(true);
    bool sawExplosion = false;
    for (int step = 0; step < 10000 && session.GetPhase() == BattlePhase::Playing;
        ++step) {
        session.Update(kStep, {}, 0.0f, 0.0f);
        sawExplosion |= std::any_of(session.GetVisualEvents().begin(),
            session.GetVisualEvents().end(),
            [](const BattleVisualEvent& event) {
                return event.effect == BattleVisualEffect::Explosion;
            });
        for (const BattleEnemy& enemy : session.GetEnemies()) {
            if (!enemy.defeated) {
                session.ApplyTargetDamage(enemy.id, 1);
            }
        }
    }
    if (!sawExplosion || session.GetPhase() != BattlePhase::Clear ||
        session.GetWaveIndex() != static_cast<int>(day1.waves.size()) - 1) {
        std::puts("FAIL: Day1 waves did not advance through Clear");
        return 1;
    }
    FirstPersonGame day2Player(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession day2Session(BattlePreviewKind::Day2, day2Player, day2, combat);
    day2Session.Start(true);
    for (int step = 0; step < 10000 &&
            day2Session.GetPhase() == BattlePhase::Playing; ++step) {
        day2Session.Update(kStep, {}, 0.0f, 0.0f);
        for (const BattleEnemy& enemy : day2Session.GetEnemies()) {
            if (!enemy.defeated) {
                day2Session.ApplyTargetDamage(enemy.id, 1);
            }
        }
    }
    if (day2Session.GetPhase() != BattlePhase::Clear ||
        day2Session.GetWaveIndex() != static_cast<int>(day2.waves.size()) - 1 ||
        day2Session.GetGeneratorHitPoints() !=
            combat.enemy.day2GeneratorHitPoints) {
        std::puts("FAIL: Day2 waves or configured generator did not reach Clear");
        return 1;
    }
    EncounterConfig splitEncounter;
    BattleWave splitWave = day1.waves.front();
    splitWave.maximumActive = 2;
    splitWave.maximumActiveByType = {2, 0, 0};
    splitWave.firstSpawnDelay = 0.0f;
    splitWave.initialSpawnInterval = 0.0f;
    splitWave.periodicSpawnInterval = 0.0f;
    splitWave.spawns = {{BattleEnemyType::MissileUnit, 1, 1, 0},
        {BattleEnemyType::MissileUnit, 1, 1, 4}};
    splitEncounter.waves.push_back(splitWave);
    FirstPersonGame splitPlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession splitSession(BattlePreviewKind::Day1, splitPlayer,
        splitEncounter, combat);
    splitSession.Start(true);
    splitSession.Update(kStep, {}, 0.0f, 0.0f);
    splitSession.Update(kStep, {}, 0.0f, 0.0f);
    if (splitSession.GetEnemies().size() != 2 ||
        splitSession.GetEnemies()[0].lane != 0 ||
        splitSession.GetEnemies()[0].spawnGroupIndex != 0 ||
        splitSession.GetEnemies()[1].lane != 4 ||
        splitSession.GetEnemies()[1].spawnGroupIndex != 1) {
        std::puts("FAIL: multiple same-type spawn groups lost their origin");
        return 1;
    }
    splitSession.SetEncounterConfig(day1);
    splitSession.Start(true);
    if (splitSession.GetWaveCount() != static_cast<int>(day1.waves.size()) ||
        !splitSession.GetEnemies().empty()) {
        std::puts("FAIL: restarting did not adopt the new encounter config");
        return 1;
    }
    GameInput reset{};
    reset.resetTarget.pressed = true;
    session.Update(kStep, reset, 0.0f, 0.0f);
    if (session.GetPhase() != BattlePhase::Ready ||
        !session.GetEnemies().empty() ||
        session.GetGeneratorHitPoints() != combat.enemy.generatorHitPoints) {
        std::puts("FAIL: battle reset retained old state");
        return 1;
    }
    FirstPersonGame retryPlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession retrySession(BattlePreviewKind::Day1, retryPlayer,
        day1, combat);
    retrySession.Start(true);
    while (!retryPlayer.GetVitality().IsDefeated()) {
        retryPlayer.ReceivePlayerHit(PlayerHitType::NeedleFinisher);
    }
    retrySession.Update(kStep, {}, 0.0f, 0.0f);
    if (retrySession.GetPhase() != BattlePhase::GameOver) {
        std::puts("FAIL: defeated player did not enter GameOver");
        return 1;
    }
    GameInput retry{};
    retry.battleStart.pressed = true;
    retrySession.Update(kStep, retry, 0.0f, 0.0f);
    if (retrySession.GetPhase() != BattlePhase::Countdown ||
        retryPlayer.GetVitality().IsDefeated() ||
        retrySession.GetGeneratorHitPoints() !=
            combat.enemy.generatorHitPoints ||
        !retrySession.GetEnemies().empty()) {
        std::puts("FAIL: Enter retry did not reset the battle and start countdown");
        return 1;
    }
    CombatSession bossSession(BattlePreviewKind::Boss, player, {}, combat);
    bossSession.Start(true);
    {
        BattleCombatConfig previewCombat = combat;
        previewCombat.boss.idleDecisionInterval = 100.0f;
        previewCombat.boss.crystalSpikeInitialDelay = 100.0f;
        previewCombat.boss.crystalCubeInitialDelay = 100.0f;
        FirstPersonGame previewPlayer(GameConfig{}, {20.0f, 5.85f, 0.0f},
            std::vector<FirstPersonTarget>{});
        CombatSession preview(BattlePreviewKind::Boss, previewPlayer, {},
            previewCombat);
        GameInput needleKey{};
        needleKey.practiceCommand = PracticeCommand::BossNeedleCombo;
        preview.Update(kStep, needleKey, 0.0f, 0.0f, true);
        if (preview.GetBoss()) {
            std::puts("FAIL: Needle Combo test key worked before the Boss preview started");
            return 1;
        }
        preview.Start(true);
        preview.Update(kStep, needleKey, 0.0f, 0.0f, true);
        if (!preview.GetBoss() ||
            preview.GetBoss()->GetMode() != BossMode::Entrance) {
            std::puts("FAIL: Needle Combo test key interrupted the Boss entrance");
            return 1;
        }
        for (int tick = 0; tick < 600 && preview.GetBoss() &&
                preview.GetBoss()->GetMode() == BossMode::Entrance; ++tick)
            preview.Update(kStep, {}, 0.0f, 0.0f, true);
        if (!preview.GetBoss() || preview.GetBoss()->GetMode() != BossMode::Idle) {
            std::puts("FAIL: Boss preview did not finish the entrance for the test key");
            return 1;
        }
        preview.Update(kStep, needleKey, 0.0f, 0.0f);
        if (preview.GetBoss()->GetMode() != BossMode::Idle) {
            std::puts("FAIL: Needle Combo test key affected a non-preview battle");
            return 1;
        }
        preview.Update(kStep, needleKey, 0.0f, 0.0f, true);
        if (preview.GetBoss()->GetMode() != BossMode::NeedleCombo) {
            std::printf("FAIL: C did not start Needle Combo in the Boss preview (phase=%d, mode=%d)\n",
                static_cast<int>(preview.GetPhase()),
                static_cast<int>(preview.GetBoss()->GetMode()));
            return 1;
        }
    }
    {
        BattleCombatConfig finisherCombat = combat;
        finisherCombat.boss.idleDecisionInterval = 100.0f;
        finisherCombat.boss.crystalSpikeInitialDelay = 100.0f;
        finisherCombat.boss.crystalCubeInitialDelay = 100.0f;
        FirstPersonGame finisherPlayer(GameConfig{}, {0.0f, 5.85f, 18.0f},
            std::vector<FirstPersonTarget>{});
        CombatSession finisherSession(BattlePreviewKind::Boss,
            finisherPlayer, {}, finisherCombat);
        finisherSession.Start(true);
        for (int tick = 0; tick < 600 && finisherSession.GetBoss() &&
                finisherSession.GetBoss()->GetMode() == BossMode::Entrance;
                ++tick) {
            finisherSession.Update(kStep, {}, 0.0f, 0.0f, true);
        }
        GameInput needleKey{};
        needleKey.practiceCommand = PracticeCommand::BossNeedleCombo;
        finisherSession.Update(kStep, needleKey, 0.0f, 0.0f, true);
        bool receivedFinisher = false;
        for (int tick = 0; tick < 240; ++tick) {
            GameInput move{};
            if (finisherPlayer.GetPlayer().GetImpactState() !=
                    PlayerImpactState::NeedleStun) {
                move.moveX = 1.0f;
            }
            finisherSession.Update(kStep, move, 0.0f, 0.0f, true);
            if (finisherPlayer.GetPlayer().GetImpactState() !=
                    PlayerImpactState::Knockback) {
                continue;
            }
            const Vector3& direction =
                finisherSession.GetBoss()->GetNeedleComboDirection();
            const Vector3& velocity = finisherPlayer.GetPlayer().GetVelocity();
            const Vector3& playerPosition =
                finisherPlayer.GetPlayer().GetPosition();
            const Vector3& bossPosition =
                finisherSession.GetBoss()->GetPosition();
            const float radialX = playerPosition.x - bossPosition.x -
                direction.x * finisherCombat.boss.needleStrikeOffset;
            const float radialZ = playerPosition.z - bossPosition.z -
                direction.z * finisherCombat.boss.needleStrikeOffset;
            const float radialLength = std::hypot(radialX, radialZ);
            const float speed = std::hypot(velocity.x, velocity.z);
            // The offset makes radial knockback observably different from Boss facing.
            if (radialLength < 0.01f ||
                (radialX * direction.x + radialZ * direction.z) /
                    radialLength > 0.98f) {
                std::puts("FAIL: Needle finisher test did not separate radial and facing directions");
                return 1;
            }
            if (speed < 0.001f ||
                (velocity.x * direction.x + velocity.z * direction.z) /
                    speed < 0.995f) {
                std::puts("FAIL: Needle finisher did not push along Boss facing");
                return 1;
            }
            receivedFinisher = true;
            break;
        }
        if (!receivedFinisher) {
            std::puts("FAIL: Needle finisher direction test did not receive impact");
            return 1;
        }
    }
    for (const auto [attack, distance] :
        {std::tuple{BattleAttackType::Punch,
                combat.boss.punchKnockbackDistance},
            std::tuple{BattleAttackType::RocketPunch,
                combat.boss.rocketKnockbackDistance}}) {
        FirstPersonGame hitPlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
            std::vector<FirstPersonTarget>{});
        CombatSession hitSession(BattlePreviewKind::Boss, hitPlayer, {}, combat);
        hitSession.Start(true);
        const float startZ = hitSession.GetBoss()->GetPosition().z;
        if (!hitSession.ApplyTargetDamage("target_boss_core", 1,
                {attack, {0.0f, 5.85f, 29.0f},
                    {0.0f, 5.85f, 30.0f}})) {
            std::puts("FAIL: Boss hit was not accepted by CombatSession");
            return 1;
        }
        hitSession.Update(kStep, {}, 0.0f, 0.0f);
        const float traveled = hitSession.GetBoss()->GetPosition().z - startZ;
        if (std::abs(traveled - distance * 2.0f /
                combat.boss.lightKnockbackDuration * kStep) >
                0.001f) {
            std::puts("FAIL: CombatSession did not apply attack-specific Boss knockback");
            return 1;
        }
    }
    FirstPersonGame carryPlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession carrySession(BattlePreviewKind::Boss, carryPlayer, {}, combat);
    carrySession.Start(true);
    if (!carrySession.ApplyTargetDamage("target_boss_core", 1,
            {BattleAttackType::Ultimate, {-1.0f, 5.85f, 30.0f},
                {0.0f, 5.85f, 30.0f}}, true) ||
        !carrySession.GetBoss()->IsUltimateKnockedDown()) {
        std::puts("FAIL: Ultimate did not knock down Boss");
        return 1;
    }
    carrySession.Update(kStep, {}, 0.0f, 0.0f);
    if (carrySession.GetBoss()->GetPosition().y <=
            combat.boss.hoverHeight ||
        std::abs(carrySession.GetBoss()->GetPreviousPosition().x) > 0.001f) {
        std::puts("FAIL: Boss did not begin Ultimate fall");
        return 1;
    }
    for (int step = 0; step < 500 &&
            carrySession.GetBoss()->IsUltimateKnockedDown(); ++step)
        carrySession.Update(kStep, {}, 0.0f, 0.0f);
    if (carrySession.GetBoss()->IsUltimateKnockedDown() ||
        carrySession.GetBoss()->GetMode() != BossMode::Idle) {
        std::puts("FAIL: Boss did not recover from nonlethal Ultimate");
        return 1;
    }
    if (!bossSession.GetBoss() ||
        std::abs(bossSession.GetBoss()->GetVisualPose().rootRotation.x +
            1.570796327f) > 0.001f ||
        std::abs(bossSession.GetBoss()->GetVisualPose().cones[0]
            .translation.x) > 0.001f) {
        std::puts("FAIL: original Boss entrance or cone pose was not preserved");
        return 1;
    }
    if (!bossSession.GetBoss() ||
        !bossSession.ApplyTargetDamage("target_boss_core", 17) ||
        bossSession.GetBoss()->GetHitPoints() != 3 ||
        !bossSession.ApplyTargetDamage("target_boss_core", 3) ||
        bossSession.GetBoss()->GetHitPoints() != 1 ||
        bossSession.ApplyTargetDamage("target_boss_core", 1)) {
        std::puts("FAIL: Boss core accepts Punch and Ultimate damage");
        return 1;
    }
    for (int step = 0; step < 600; ++step) {
        bossSession.Update(kStep, {}, 0.0f, 0.0f);
        for (const BattleProjectile& projectile : bossSession.GetProjectiles()) {
            bossSession.ApplyTargetDamage(projectile.id, 1);
        }
    }
    if (!bossSession.ApplyTargetDamage("target_boss_core", 1)) {
        std::puts("FAIL: Boss core remained locked after Full Barrage");
        return 1;
    }
    int smallDefeatExplosions = 0;
    int finalDefeatExplosions = 0;
    int defeatModeCues = 0;
    bool heldFinalExplosion = false;
    bool finalExplosionScaleCorrect = true;
    bool smallExplosionScaleCorrect = true;
    int finalExplosionStep = -1;
    int clearStep = -1;
    for (int step = 0; step < 300; ++step) {
        bossSession.Update(kStep, {}, 0.0f, 0.0f);
        for (const BattleFeedbackEvent event : bossSession.GetFeedbackEvents()) {
            smallDefeatExplosions +=
                event == BattleFeedbackEvent::BossDefeatSmallExplosion;
            finalDefeatExplosions +=
                event == BattleFeedbackEvent::BossDefeated;
            if (event == BattleFeedbackEvent::BossDefeated) {
                heldFinalExplosion = bossSession.GetPhase() ==
                    BattlePhase::Playing &&
                    bossSession.HasActiveExplosionEffects();
                finalExplosionScaleCorrect &= std::count_if(
                    bossSession.GetVisualEvents().begin(),
                    bossSession.GetVisualEvents().end(),
                    [](const BattleVisualEvent& visual) {
                        return visual.effect == BattleVisualEffect::Explosion &&
                            std::abs(visual.scale - 5.7f) < 0.001f;
                    }) == 1;
                finalExplosionStep = step;
            }
            if (event == BattleFeedbackEvent::BossDefeatSmallExplosion) {
                smallExplosionScaleCorrect &= std::any_of(
                    bossSession.GetVisualEvents().begin(),
                    bossSession.GetVisualEvents().end(),
                    [](const BattleVisualEvent& visual) {
                        return visual.effect == BattleVisualEffect::Explosion &&
                            std::abs(visual.scale - 0.72f) < 0.001f;
                    });
            }
            defeatModeCues +=
                event == BattleFeedbackEvent::BossNeedlePoseChanged;
        }
        for (const BattleProjectile& projectile : bossSession.GetProjectiles()) {
            bossSession.ApplyTargetDamage(projectile.id, 1);
        }
        if (clearStep < 0 && bossSession.GetPhase() == BattlePhase::Clear)
            clearStep = step;
    }
    if (bossSession.GetPhase() != BattlePhase::Clear ||
        smallDefeatExplosions == 0 || finalDefeatExplosions != 1 ||
        !heldFinalExplosion || !finalExplosionScaleCorrect ||
        !smallExplosionScaleCorrect || finalExplosionStep < 0 ||
        clearStep - finalExplosionStep < 58 ||
        bossSession.HasActiveExplosionEffects() ||
        defeatModeCues != 0) {
        std::puts("FAIL: Boss defeat explosion sequence or Clear was incorrect");
        return 1;
    }
    FirstPersonGame chargePlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession chargeSession(BattlePreviewKind::ChargeUnit, chargePlayer, {}, combat);
    chargeSession.Start(true);
    if (chargeSession.GetHitboxes().size() != 2 ||
        std::abs(chargeSession.GetHitboxes().front().radius -
            combat.enemy.radius) > 0.00001f) {
        std::puts("FAIL: ChargeUnit collision sphere differs from enemy rule");
        return 1;
    }
    bool sawShieldEffect = false;
    for (int step = 0; step < 900 &&
            chargePlayer.GetVitality().GetShieldLayers() == 3; ++step) {
        chargeSession.Update(kStep, {}, 0.0f, 0.0f);
        sawShieldEffect |= std::any_of(chargeSession.GetVisualEvents().begin(),
            chargeSession.GetVisualEvents().end(),
            [](const BattleVisualEvent& event) {
                return event.effect == BattleVisualEffect::ShieldHit &&
                    event.shieldImpact == ShieldImpactState::Broken;
            });
    }
    if (!sawShieldEffect || chargePlayer.GetVitality().GetShieldLayers() >= 3 ||
        chargeSession.GetEnemies().empty() ||
        chargeSession.GetEnemies().front().defeated) {
        if (!chargeSession.GetEnemies().empty()) {
            const BattleEnemy& enemy = chargeSession.GetEnemies().front();
            std::printf("FAIL: ChargeUnit shield=%d state=%d position=(%.2f,%.2f,%.2f)\n",
                chargePlayer.GetVitality().GetShieldLayers(),
                static_cast<int>(enemy.chargeState), enemy.position.x,
                enemy.position.y, enemy.position.z);
        } else {
            std::puts("FAIL: ChargeUnit disappeared");
        }
        return 1;
    }
    FirstPersonGame wallPlayer(GameConfig{}, {15.0f, 5.85f, -12.0f},
        std::vector<FirstPersonTarget>{});
    BattleCombatConfig wallCombat = combat;
    wallCombat.enemy.chargeTargetPassDistance = 1000.0f;
    CombatSession wallSession(BattlePreviewKind::ChargeUnit, wallPlayer, {}, wallCombat);
    wallSession.Start(true);
    bool chargePrepared = false;
    bool heardWallImpact = false;
    bool wallSoundDuringCharge = false;
    for (int step = 0; step < 1800 && !heardWallImpact; ++step) {
        GameInput input{};
        if (chargePrepared) input.moveX = 1.0f;
        wallSession.Update(kStep, input, 0.0f, 0.0f);
        if (!wallSession.GetEnemies().empty()) {
            const BattleEnemy& enemy = wallSession.GetEnemies().front();
            chargePrepared |= enemy.chargeState ==
                BattleEnemy::ChargeState::Preparing;
            heardWallImpact = std::find(wallSession.GetFeedbackEvents().begin(),
                wallSession.GetFeedbackEvents().end(),
                BattleFeedbackEvent::ChargeWallImpact) !=
                wallSession.GetFeedbackEvents().end();
            wallSoundDuringCharge = heardWallImpact &&
                enemy.chargeState == BattleEnemy::ChargeState::Charging &&
                enemy.chargeReachedObstacle;
        }
    }
    if (!chargePrepared || !heardWallImpact || !wallSoundDuringCharge) {
        std::puts("FAIL: ChargeUnit wall impact cue or deferred transition");
        return 1;
    }
    wallSession.Update(kStep, {}, 0.0f, 0.0f);
    if (wallSession.GetEnemies().empty() ||
        wallSession.GetEnemies().front().chargeState !=
            BattleEnemy::ChargeState::ReacquiringTarget ||
        std::find(wallSession.GetFeedbackEvents().begin(),
            wallSession.GetFeedbackEvents().end(),
            BattleFeedbackEvent::ChargeWallImpact) !=
            wallSession.GetFeedbackEvents().end()) {
        std::puts("FAIL: ChargeUnit wall impact repeated or did not reacquire");
        return 1;
    }
    FirstPersonGame missilePlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession missileSession(BattlePreviewKind::MissileUnit,
        missilePlayer, {}, combat);
    missileSession.Start(true);
    const auto initialHitboxes = missileSession.GetHitboxes();
    if (initialHitboxes.size() != 2 ||
        initialHitboxes.front().kind != BattleHitboxKind::Enemy ||
        std::abs(initialHitboxes.front().radius - combat.enemy.radius) >
            0.00001f ||
        initialHitboxes.front().center.y !=
            combat.enemy.dropStartHeight) {
        std::puts("FAIL: enemy hitbox did not expose simulation radius and spawn center");
        return 1;
    }
    const BattleHitbox& generatorHitbox = initialHitboxes.back();
    if (generatorHitbox.kind != BattleHitboxKind::DefenseGenerator ||
        generatorHitbox.center.x != 0.0f ||
        std::abs(generatorHitbox.center.y -
            (combat.enemy.combatHeightMinimum +
                combat.enemy.combatHeightMaximum) * 0.5f) > 0.00001f ||
        generatorHitbox.center.z != -16.0f ||
        generatorHitbox.radius != 1.25f) {
        std::puts("FAIL: generator hitbox does not match the wall Target model");
        return 1;
    }
    bool launched = false;
    bool turnedTowardBase = false;
    bool projectileHitboxMatched = false;
    for (int step = 0; step < 1200 &&
            missileSession.GetPhase() == BattlePhase::Playing; ++step) {
        missileSession.Update(kStep, {}, 0.0f, 0.0f);
        launched |= !missileSession.GetProjectiles().empty();
        for (const BattleProjectile& projectile :
                missileSession.GetProjectiles()) {
            for (const BattleHitbox& hitbox : missileSession.GetHitboxes()) {
                if (hitbox.id == projectile.id &&
                    hitbox.kind == BattleHitboxKind::Projectile &&
                    std::abs(hitbox.radius -
                        combat.projectile.missileRadius) < 0.00001f &&
                    std::abs(hitbox.previousCenter.z -
                        projectile.previousPosition.z) < 0.00001f)
                    projectileHitboxMatched = true;
            }
            turnedTowardBase |= projectile.missileFlightState ==
                BattleProjectile::MissileFlightState::BaseRun &&
                projectile.direction.x * projectile.position.x <= 0.0f &&
                projectile.direction.y == 0.0f &&
                projectile.targetPosition.x == generatorHitbox.center.x &&
                projectile.targetPosition.z == generatorHitbox.center.z;
        }
    }
    if (!launched || !turnedTowardBase || !projectileHitboxMatched ||
        (missileSession.GetGeneratorHitPoints() ==
                combat.enemy.generatorHitPoints &&
            missilePlayer.GetVitality().GetShieldLayers() == 3)) {
        std::puts("FAIL: MissileUnit did not turn toward base or hit player/base");
        return 1;
    }
    FirstPersonGame generatorPlayer(GameConfig{}, {20.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession generatorSession(BattlePreviewKind::Practice,
        generatorPlayer, {}, combat);
    GameInput singleMissile{};
    singleMissile.practiceCommand = PracticeCommand::SingleMissile;
    generatorSession.Update(kStep, singleMissile, 0.0f, 0.0f);
    bool missileStayedAtLaunchHeight = true;
    for (int step = 0; step < 900 &&
            generatorSession.GetGeneratorHitPoints() ==
                combat.enemy.generatorHitPoints;
            ++step) {
        generatorSession.Update(kStep, {}, 0.0f, 0.0f);
        for (const BattleProjectile& projectile :
                generatorSession.GetProjectiles()) {
            missileStayedAtLaunchHeight &= projectile.position.y >=
                combat.enemy.combatHeightMinimum &&
                projectile.position.y <= combat.enemy.combatHeightMaximum &&
                projectile.direction.y == 0.0f;
        }
    }
    if (!missileStayedAtLaunchHeight ||
        generatorSession.GetGeneratorHitPoints() !=
            combat.enemy.generatorHitPoints - 1) {
        std::puts("FAIL: launch-height generator did not receive one missile hit");
        return 1;
    }
    BattleCombatConfig defenseCombat = combat;
    defenseCombat.enemy.generatorHitPoints = 1;
    defenseCombat.enemy.baseHitPoints = 1;
    FirstPersonGame defensePlayer(GameConfig{}, {20.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession defenseSession(BattlePreviewKind::Practice,
        defensePlayer, {}, defenseCombat);
    const auto hasDefenseHitbox = [&](BattleHitboxKind kind) {
        const auto hitboxes = defenseSession.GetHitboxes();
        return std::any_of(hitboxes.begin(), hitboxes.end(),
            [kind](const BattleHitbox& hitbox) { return hitbox.kind == kind; });
    };
    if (!hasDefenseHitbox(BattleHitboxKind::DefenseGenerator) ||
        hasDefenseHitbox(BattleHitboxKind::Base)) {
        std::puts("FAIL: practice must expose the active generator hitbox");
        return 1;
    }
    GameInput missileLine{};
    missileLine.practiceCommand = PracticeCommand::MissileLine;
    defenseSession.Update(kStep, missileLine, 0.0f, 0.0f);
    bool hadMultipleProjectiles = false;
    for (int step = 0; step < 1200 &&
            defenseSession.GetDefenseState() == DefenseState::ShieldActive;
            ++step) {
        defenseSession.Update(kStep, {}, 0.0f, 0.0f);
        hadMultipleProjectiles |= defenseSession.GetProjectiles().size() >= 2;
    }
    if (defenseSession.GetDefenseState() != DefenseState::ShieldFading ||
        defenseSession.GetGeneratorHitPoints() != 0 ||
        defenseSession.GetBaseHitPoints() != 1 ||
        defenseSession.GetDefenseBarrierOpacity() <= 0.0f ||
        !hadMultipleProjectiles || defenseSession.GetProjectiles().empty() ||
        !defenseSession.GetDefenseShockwave().active ||
        defenseSession.GetDefenseShockwave().radius != 0.0f ||
        std::abs(defenseSession.GetDefenseWarningRemaining() - 2.0f) > 0.001f ||
        std::count(defenseSession.GetFeedbackEvents().begin(),
            defenseSession.GetFeedbackEvents().end(),
            BattleFeedbackEvent::GeneratorDestroyed) != 1 ||
        std::count_if(defenseSession.GetVisualEvents().begin(),
            defenseSession.GetVisualEvents().end(),
            [](const BattleVisualEvent& visual) {
                return visual.effect == BattleVisualEffect::Explosion &&
                    std::abs(visual.scale - 2.025f) < 0.001f;
            }) != 1) {
        std::puts("FAIL: generator break did not start the warning and delayed shockwave");
        return 1;
    }
    std::vector<std::string> shockwaveTargetIds;
    for (const BattleProjectile& projectile : defenseSession.GetProjectiles())
        shockwaveTargetIds.push_back(projectile.id);
    int shockwaveExplosions = 0;
    float lastExplosionDistance = -1.0f;
    for (int step = 0; step < 30; ++step) {
        defenseSession.Update(kStep, {}, 0.0f, 0.0f);
        shockwaveExplosions += static_cast<int>(std::count(
            defenseSession.GetFeedbackEvents().begin(),
            defenseSession.GetFeedbackEvents().end(),
            BattleFeedbackEvent::ProjectileExploded));
        for (const BattleVisualEvent& event : defenseSession.GetVisualEvents()) {
            if (event.effect != BattleVisualEffect::Explosion) continue;
            const float distance = std::hypot(
                event.position.x - DefenseLayout::kGeneratorPosition.x,
                event.position.z - DefenseLayout::kGeneratorPosition.z);
            if (lastExplosionDistance > distance + 0.1f) {
                std::puts("FAIL: shockwave exploded a distant missile before a near one");
                return 1;
            }
            lastExplosionDistance = distance;
        }
    }
    if (shockwaveExplosions != static_cast<int>(shockwaveTargetIds.size()) ||
        !defenseSession.GetProjectiles().empty() ||
        defenseSession.GetDefenseShockwave().active) {
        std::puts("FAIL: the shockwave did not explode each old missile once");
        return 1;
    }
    GameInput missileAfterBreak{};
    missileAfterBreak.practiceCommand = PracticeCommand::SingleMissile;
    defenseSession.Update(kStep, missileAfterBreak, 0.0f, 0.0f);
    if (defenseSession.GetProjectiles().size() != 1 ||
        defenseSession.GetProjectiles().front().targetPosition.z !=
            DefenseLayout::kBasePosition.z ||
        std::count(defenseSession.GetFeedbackEvents().begin(),
            defenseSession.GetFeedbackEvents().end(),
            BattleFeedbackEvent::GeneratorDestroyed) != 0) {
        std::puts("FAIL: new projectiles were blocked or the shield-break event repeated");
        return 1;
    }
    if (defenseSession.GetDefenseState() != DefenseState::ShieldFading ||
        defenseSession.GetBaseHitPoints() != 1 ||
        defenseSession.GetDefenseBarrierOpacity() <= 0.0f ||
        defenseSession.GetDefenseBarrierOpacity() >= 1.0f ||
        defenseSession.GetDefenseWarningRemaining() <= 0.0f) {
        std::puts("FAIL: Base was not protected during the barrier fade");
        return 1;
    }
    for (int step = 0; step < 40 &&
            defenseSession.GetDefenseState() != DefenseState::BaseExposed;
            ++step) {
        defenseSession.Update(kStep, {}, 0.0f, 0.0f);
    }
    if (defenseSession.GetDefenseState() != DefenseState::BaseExposed ||
        defenseSession.IsDefenseBarrierActive() ||
        defenseSession.GetDefenseBarrierOpacity() != 0.0f ||
        defenseSession.GetDefenseWarningRemaining() <= 0.0f ||
        !hasDefenseHitbox(BattleHitboxKind::Base) ||
        hasDefenseHitbox(BattleHitboxKind::DefenseGenerator)) {
        std::puts("FAIL: energy wall did not finish its one-second fade");
        return 1;
    }
    GameInput baseMissile{};
    baseMissile.practiceCommand = PracticeCommand::SingleMissile;
    defenseSession.Update(kStep, baseMissile, 0.0f, 0.0f);
    for (int step = 0; step < 1200 &&
            defenseSession.GetBaseHitPoints() > 0; ++step) {
        defenseSession.Update(kStep, {}, 0.0f, 0.0f);
    }
    if (defenseSession.GetBaseHitPoints() != 0 ||
        defenseSession.GetPhase() != BattlePhase::Ready) {
        std::puts("FAIL: exposed 1 HP Base or practice GameOver rule is incorrect");
        return 1;
    }
    GameInput resetDefense{};
    resetDefense.resetTarget.pressed = true;
    defenseSession.Update(kStep, resetDefense, 0.0f, 0.0f);
    if (defenseSession.GetDefenseState() != DefenseState::ShieldActive ||
        defenseSession.GetGeneratorHitPoints() != 1 ||
        defenseSession.GetBaseHitPoints() != 1 ||
        defenseSession.GetDefenseBarrierOpacity() != 1.0f ||
        defenseSession.GetDefenseWarningRemaining() != 0.0f) {
        std::puts("FAIL: defense reset did not restore generator, Base and wall");
        return 1;
    }
    BattleCombatConfig directBombCombat = combat;
    directBombCombat.projectile.bombOscillationAmplitude = 0.0f;
    FirstPersonGame bombTargetPlayer(GameConfig{}, {20.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession bombTargetSession(BattlePreviewKind::Practice,
        bombTargetPlayer, {}, directBombCombat);
    GameInput floatingBombs{};
    floatingBombs.practiceCommand = PracticeCommand::FloatingBombs;
    bombTargetSession.Update(kStep, floatingBombs, 0.0f, 0.0f);
    int shieldBombExplosions = 0;
    bool explosionAtGenerator = false;
    for (int step = 0; step < 1200; ++step) {
        bombTargetSession.Update(kStep, {}, 0.0f, 0.0f);
        shieldBombExplosions += static_cast<int>(std::count(
            bombTargetSession.GetFeedbackEvents().begin(),
            bombTargetSession.GetFeedbackEvents().end(),
            BattleFeedbackEvent::ProjectileExploded));
        for (const BattleVisualEvent& event : bombTargetSession.GetVisualEvents()) {
            explosionAtGenerator |= event.effect == BattleVisualEffect::Explosion &&
                event.position.z > DefenseLayout::kWallZ +
                    directBombCombat.projectile.bombRadius + 0.1f;
        }
    }
    if (shieldBombExplosions != 0 || !explosionAtGenerator ||
        bombTargetSession.GetGeneratorHitPoints() !=
            combat.enemy.generatorHitPoints - 5 ||
        bombTargetSession.GetBaseHitPoints() !=
            combat.enemy.baseHitPoints) {
        std::puts("FAIL: direct bomb contact did not damage the generator");
        return 1;
    }
    BattleCombatConfig wallOnlyBombCombat = combat;
    wallOnlyBombCombat.projectile.bombOscillationAmplitude = 0.0f;
    wallOnlyBombCombat.projectile.bombRadius = 0.05f;
    FirstPersonGame wallOnlyBombPlayer(GameConfig{}, {20.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession wallOnlyBombSession(BattlePreviewKind::Practice,
        wallOnlyBombPlayer, {}, wallOnlyBombCombat);
    wallOnlyBombSession.Update(kStep, floatingBombs, 0.0f, 0.0f);
    int wallOnlyExplosions = 0;
    for (int step = 0; step < 1200; ++step) {
        wallOnlyBombSession.Update(kStep, {}, 0.0f, 0.0f);
        wallOnlyExplosions += static_cast<int>(std::count(
            wallOnlyBombSession.GetFeedbackEvents().begin(),
            wallOnlyBombSession.GetFeedbackEvents().end(),
            BattleFeedbackEvent::ProjectileExploded));
    }
    if (wallOnlyExplosions != 5 ||
        wallOnlyBombSession.GetGeneratorHitPoints() !=
            wallOnlyBombCombat.enemy.generatorHitPoints) {
        std::puts("FAIL: wall-only bomb contact damaged the generator");
        return 1;
    }
    BattleCombatConfig raisedWallCombat = testCombat;
    raisedWallCombat.projectile.bombRadius = 0.05f;
    raisedWallCombat.projectile.bombOscillationAmplitude = 0.0f;
    raisedWallCombat.projectile.bombSpeed = 5000.0f;
    FirstPersonGame raisedWallPlayer(GameConfig{}, {20.0f, 14.15f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession raisedWallSession(BattlePreviewKind::Practice,
        raisedWallPlayer, {}, raisedWallCombat);
    raisedWallSession.Update(kStep, floatingBombs, 0.0f, 0.0f);
    if (!raisedWallSession.GetProjectiles().empty() ||
        raisedWallSession.GetGeneratorHitPoints() !=
            raisedWallCombat.enemy.generatorHitPoints ||
        std::count(raisedWallSession.GetFeedbackEvents().begin(),
            raisedWallSession.GetFeedbackEvents().end(),
            BattleFeedbackEvent::ProjectileExploded) != 1) {
        std::puts("FAIL: raised shield wall did not stop a fast off-generator bomb");
        return 1;
    }
    BattleCombatConfig fastDirectBombCombat = testCombat;
    fastDirectBombCombat.projectile.bombOscillationAmplitude = 0.0f;
    fastDirectBombCombat.projectile.bombSpeed = 5000.0f;
    FirstPersonGame fastDirectBombPlayer(GameConfig{}, {20.0f, 14.15f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession fastDirectBombSession(BattlePreviewKind::Practice,
        fastDirectBombPlayer, {}, fastDirectBombCombat);
    fastDirectBombSession.Update(kStep, floatingBombs, 0.0f, 0.0f);
    if (!fastDirectBombSession.GetProjectiles().empty() ||
        fastDirectBombSession.GetGeneratorHitPoints() !=
            fastDirectBombCombat.enemy.generatorHitPoints - 1) {
        std::puts("FAIL: fast bomb missed the raised generator hitbox");
        return 1;
    }
    static_assert(IsShieldBlockedBomb(BattleProjectileType::WeavingBomb));
    static_assert(IsShieldBlockedBomb(BattleProjectileType::WeavingBaseAttackBomb));
    static_assert(IsShieldBlockedBomb(BattleProjectileType::CrystalCube));
    static_assert(!IsShieldBlockedBomb(BattleProjectileType::BaseAttackMissile));
    static_assert(!IsShieldBlockedBomb(BattleProjectileType::CrystalSpike));
    BattleCombatConfig fastBombCombat = defenseCombat;
    fastBombCombat.projectile.bombSpeed = 5000.0f;
    FirstPersonGame fastBombPlayer(GameConfig{}, {20.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession fastBombSession(BattlePreviewKind::Practice,
        fastBombPlayer, {}, fastBombCombat);
    GameInput breakWithMissile{};
    breakWithMissile.practiceCommand = PracticeCommand::SingleMissile;
    fastBombSession.Update(kStep, breakWithMissile, 0.0f, 0.0f);
    for (int step = 0; step < 900 &&
            fastBombSession.GetDefenseState() == DefenseState::ShieldActive;
            ++step) {
        fastBombSession.Update(kStep, {}, 0.0f, 0.0f);
    }
    GameInput fastBombCommand{};
    fastBombCommand.practiceCommand = PracticeCommand::FloatingBombs;
    fastBombSession.Update(kStep, fastBombCommand, 0.0f, 0.0f);
    if (fastBombSession.GetDefenseState() != DefenseState::ShieldFading ||
        fastBombSession.GetBaseHitPoints() != 1 ||
        !fastBombSession.GetProjectiles().empty() ||
        std::count(fastBombSession.GetFeedbackEvents().begin(),
            fastBombSession.GetFeedbackEvents().end(),
            BattleFeedbackEvent::ProjectileExploded) != 1) {
        std::puts("FAIL: a high-speed bomb crossed the fading shield");
        return 1;
    }
    for (int step = 0; step < 65 &&
            fastBombSession.GetDefenseState() != DefenseState::BaseExposed;
            ++step) {
        fastBombSession.Update(kStep, {}, 0.0f, 0.0f);
    }
    if (fastBombSession.GetDefenseState() != DefenseState::BaseExposed ||
        fastBombSession.GetBaseHitPoints() != 1) {
        std::puts("FAIL: shield fade did not protect the Base from bombs");
        return 1;
    }
    fastBombSession.Update(kStep, fastBombCommand, 0.0f, 0.0f);
    if (fastBombSession.GetBaseHitPoints() != 0) {
        std::puts("FAIL: an exposed Base was not hit by a fast bomb");
        return 1;
    }
    BattleCombatConfig offLaneCombat = combat;
    offLaneCombat.enemy.deploymentMinimumX = -24.0f;
    offLaneCombat.enemy.deploymentMaximumX = 8.0f;
    offLaneCombat.enemy.bomberMinimumMoveSpeed = 0.001f;
    offLaneCombat.enemy.bomberMaximumMoveSpeed = 0.001f;
    offLaneCombat.enemy.bomberInitialFireDelay = 0.0f;
    offLaneCombat.enemy.bomberFireCooldown = 100.0f;
    FirstPersonGame offLanePlayer(GameConfig{}, {20.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession offLaneSession(BattlePreviewKind::Practice,
        offLanePlayer, {}, offLaneCombat);
    GameInput spawnBomber{};
    spawnBomber.practiceCommand = PracticeCommand::Bomber;
    offLaneSession.Update(kStep, spawnBomber, 0.0f, 0.0f);
    bool sawOffLaneBomb = false;
    bool offLaneBombFinished = false;
    for (int step = 0; step < 1600; ++step) {
        offLaneSession.Update(kStep, {}, 0.0f, 0.0f);
        for (const BattleProjectile& projectile :
                offLaneSession.GetProjectiles()) {
            if (projectile.type != BattleProjectileType::WeavingBomb)
                continue;
            sawOffLaneBomb = true;
            if (projectile.direction.x != 0.0f ||
                projectile.direction.y != 0.0f ||
                projectile.direction.z != -1.0f ||
                projectile.forwardPosition.x > -3.5f) {
                std::printf("FAIL: Bomber bomb aimed at the defense generator (x=%.3f, dir=%.3f/%.3f/%.3f)\n",
                    projectile.forwardPosition.x, projectile.direction.x,
                    projectile.direction.y, projectile.direction.z);
                return 1;
            }
        }
        offLaneBombFinished |= sawOffLaneBomb &&
            offLaneSession.GetProjectiles().empty();
    }
    if (!sawOffLaneBomb || !offLaneBombFinished ||
        offLaneSession.GetGeneratorHitPoints() !=
            combat.enemy.generatorHitPoints) {
        std::puts("FAIL: off-lane Bomber bomb damaged the small generator");
        return 1;
    }
    FirstPersonGame countdownPlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession countdownSession(BattlePreviewKind::MissileUnit,
        countdownPlayer, {}, combat);
    countdownPlayer.ReceivePlayerHit(PlayerHitType::Projectile);
    GameInput moving{};
    moving.moveY = 1.0f;
    countdownSession.Update(kStep, moving, 0.0f, 0.0f);
    if (countdownPlayer.GetPlayer().GetPosition().z == 0.0f) {
        std::puts("FAIL: Ready state did not update player movement");
        return 1;
    }
    countdownSession.Start();
    const Vector3 resetPosition = countdownPlayer.GetPlayer().GetPosition();
    if (countdownPlayer.GetVitality().GetShieldLayers() != 3 ||
        std::abs(resetPosition.z) > 0.001f) {
        std::puts("FAIL: starting countdown did not reset player");
        return 1;
    }
    for (int step = 0; step < 60; ++step) {
        countdownSession.Update(kStep, moving, 0.0f, 0.0f);
    }
    if (countdownSession.GetPhase() != BattlePhase::Countdown ||
        !countdownSession.GetEnemies().empty() ||
        std::abs(countdownPlayer.GetPlayer().GetPosition().z) > 0.001f) {
        std::puts("FAIL: countdown simulated player or spawned enemies");
        return 1;
    }
    FirstPersonGame windupPlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession windupSession(BattlePreviewKind::MissileUnit,
        windupPlayer, {}, combat);
    windupSession.Start(true);
    for (int step = 0; step < 600 &&
            windupSession.GetEnemies().front().missileState !=
                BattleEnemy::MissileState::FireWindup; ++step) {
        windupSession.Update(kStep, {}, 0.0f, 0.0f);
    }
    if (windupSession.GetEnemies().front().missileState !=
            BattleEnemy::MissileState::FireWindup ||
        !windupSession.GetProjectiles().empty()) {
        std::puts("FAIL: MissileUnit skipped fire windup");
        return 1;
    }
    for (int step = 0; step < 30 && windupSession.GetProjectiles().empty();
        ++step) {
        windupSession.Update(kStep, {}, 0.0f, 0.0f);
    }
    if (windupSession.GetProjectiles().empty() ||
        windupSession.GetEnemies().front().missileState !=
            BattleEnemy::MissileState::FireRecovery ||
        std::count(windupSession.GetFeedbackEvents().begin(),
            windupSession.GetFeedbackEvents().end(),
            BattleFeedbackEvent::ProjectileLaunched) != 1) {
        std::puts("FAIL: MissileUnit did not launch after windup");
        return 1;
    }
    FirstPersonGame bomberPlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession bomberSession(BattlePreviewKind::Bomber, bomberPlayer, {},
        combat);
    bomberSession.Start(true);
    const float bomberSpeed = std::abs(
        bomberSession.GetEnemies().front().velocity.x);
    if (bomberSpeed < combat.enemy.bomberMinimumMoveSpeed ||
        bomberSpeed > combat.enemy.bomberMaximumMoveSpeed) {
        std::puts("FAIL: Bomber patrol speed is outside original range");
        return 1;
    }
    bool droppedBomb = false;
    bool bombMovedLaterally = false;
    bool bombStayedInFlightBand = true;
    bool bombFlewStraight = true;
    bool bombHitboxMatched = false;
    for (int step = 0; step < 900 &&
            bomberSession.GetPhase() == BattlePhase::Playing; ++step) {
        bomberSession.Update(kStep, {}, 0.0f, 0.0f);
        droppedBomb |= !bomberSession.GetProjectiles().empty();
        for (const BattleProjectile& projectile :
                bomberSession.GetProjectiles()) {
            for (const BattleHitbox& hitbox : bomberSession.GetHitboxes()) {
                if (hitbox.id == projectile.id &&
                    std::abs(hitbox.radius - combat.projectile.bombRadius) <
                        0.00001f) bombHitboxMatched = true;
            }
            bombMovedLaterally |= std::abs(projectile.position.x -
                projectile.forwardPosition.x) > 0.1f;
            bombStayedInFlightBand &= projectile.position.y >=
                combat.enemy.combatHeightMinimum &&
                projectile.position.y <=
                combat.enemy.combatHeightMaximum;
            bombFlewStraight &= projectile.direction.x == 0.0f &&
                projectile.direction.y == 0.0f &&
                projectile.direction.z == -1.0f;
        }
    }
    if (!droppedBomb || !bombMovedLaterally || !bombHitboxMatched ||
        !bombStayedInFlightBand || !bombFlewStraight) {
        std::puts("FAIL: Bomber bomb did not fly forward with lateral oscillation");
        return 1;
    }
    FirstPersonGame aimPlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession aimSession(BattlePreviewKind::Boss, aimPlayer, {}, combat);
    aimSession.Start(true);
    GameInput singleRocket{};
    singleRocket.leftMouseDown = true;
    bool bossDodgedAim = false;
    for (int step = 0; step < 150 &&
            aimSession.GetPhase() == BattlePhase::Playing; ++step) {
        aimSession.Update(kStep, singleRocket, 0.0f, 0.0f);
        bossDodgedAim |= aimSession.GetBoss() &&
            aimSession.GetBoss()->DidBeginRocketDodgeThisStep();
    }
    if (!bossDodgedAim) {
        std::puts("FAIL: CombatSession did not send charged Rocket aim to Boss");
        return 1;
    }
    FirstPersonGame ultimatePlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession ultimateSession(BattlePreviewKind::Boss, ultimatePlayer,
        {}, combat);
    ultimateSession.Start(true);
    GameInput dualRocket{};
    dualRocket.leftMouseDown = true;
    dualRocket.rightMouseDown = true;
    bool dodgedUltimateCharge = false;
    for (int step = 0; step < 240; ++step) {
        ultimateSession.Update(kStep, dualRocket, 0.0f, 0.0f);
        dodgedUltimateCharge |= ultimateSession.GetBoss() &&
            ultimateSession.GetBoss()->DidBeginRocketDodgeThisStep();
    }
    if (ultimatePlayer.GetUltimateState() != UltimateState::Ready ||
        dodgedUltimateCharge) {
        std::puts("FAIL: dual Rocket charge did not prepare Ultimate cleanly");
        return 1;
    }
    bool ultimateLaunched = false;
    for (int step = 0; step < 120; ++step) {
        ultimateSession.Update(kStep, {}, 0.0f, 0.0f);
        ultimateLaunched |= ultimatePlayer.GetEvents().ultimateLaunched;
    }
    if (!ultimateLaunched || !ultimateSession.GetBoss() ||
        ultimateSession.GetBoss()->GetHitPoints() >= combat.boss.coreHitPoints) {
        std::puts("FAIL: Ultimate did not hit Boss through battle collision");
        return 1;
    }
    BattleCombatConfig crystalCombat = combat;
    crystalCombat.boss.idleDecisionInterval = 100.0f;
    crystalCombat.boss.crystalSpikeInitialDelay = 0.05f;
    crystalCombat.boss.crystalSpikeInterval = 100.0f;
    crystalCombat.boss.crystalCubeInitialDelay = 100.0f;
    FirstPersonGame crystalPlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession crystalSession(BattlePreviewKind::Boss, crystalPlayer,
        {}, crystalCombat);
    crystalSession.Start(true);
    bool launchedFromSlot = false;
    bool spikeHitboxMatched = false;
    for (int step = 0; step < 180; ++step) {
        crystalSession.Update(kStep, {}, 0.0f, 0.0f);
        for (const BattleProjectile& projectile :
                crystalSession.GetProjectiles()) {
            if (projectile.type == BattleProjectileType::CrystalSpike &&
                projectile.definition.flightRule ==
                    ProjectileFlightRule::StraightLine &&
                projectile.definition.speed ==
                    crystalCombat.projectile.crystalSpikeSpeed &&
                projectile.position.y >=
                    crystalCombat.enemy.combatHeightMinimum &&
                projectile.position.y <= crystalCombat.enemy.combatHeightMaximum &&
                projectile.direction.y == 0.0f &&
                projectile.direction.z < 0.0f) {
                launchedFromSlot = true;
                for (const BattleHitbox& hitbox : crystalSession.GetHitboxes()) {
                    if (hitbox.id == projectile.id &&
                        std::abs(hitbox.radius -
                            crystalCombat.projectile.crystalSpikeRadius) <
                            0.00001f) spikeHitboxMatched = true;
                }
            }
        }
    }
    if (!launchedFromSlot || !spikeHitboxMatched) {
        std::puts("FAIL: Boss Spike did not launch on a horizontal path");
        return 1;
    }
    BattleCombatConfig cubeCombat = crystalCombat;
    cubeCombat.boss.crystalSpikeInitialDelay = 100.0f;
    cubeCombat.boss.crystalCubeInitialDelay = 0.05f;
    cubeCombat.boss.crystalCubeInterval = 100.0f;
    FirstPersonGame cubePlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession cubeSession(BattlePreviewKind::Boss, cubePlayer,
        {}, cubeCombat);
    cubeSession.Start(true);
    bool cubeHitboxMatched = false;
    bool cubeOscillated = false;
    for (int step = 0; step < 180; ++step) {
        cubeSession.Update(kStep, {}, 0.0f, 0.0f);
        for (const BattleProjectile& projectile : cubeSession.GetProjectiles()) {
            if (projectile.type != BattleProjectileType::CrystalCube ||
                projectile.definition.flightRule !=
                    ProjectileFlightRule::Weaving ||
                projectile.definition.speed !=
                    cubeCombat.projectile.crystalCubeSpeed ||
                projectile.position.y <
                    cubeCombat.enemy.combatHeightMinimum ||
                projectile.position.y > cubeCombat.enemy.combatHeightMaximum ||
                projectile.direction.y != 0.0f ||
                projectile.direction.z >= 0.0f) continue;
            cubeOscillated |= std::abs(projectile.position.x -
                projectile.forwardPosition.x) > 0.1f;
            for (const BattleHitbox& hitbox : cubeSession.GetHitboxes()) {
                if (hitbox.id == projectile.id &&
                    std::abs(hitbox.radius -
                        cubeCombat.projectile.crystalCubeRadius) < 0.00001f)
                    cubeHitboxMatched = true;
            }
        }
    }
    if (!cubeHitboxMatched || !cubeOscillated) {
        std::puts("FAIL: Boss Cube altitude, hitbox or lateral oscillation");
        return 1;
    }
    BattleCombatConfig cubeDirectCombat = cubeCombat;
    cubeDirectCombat.projectile.crystalCubeOscillationAmplitude = 0.0f;
    FirstPersonGame cubeWallPlayer(GameConfig{}, {20.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession cubeWallSession(BattlePreviewKind::Boss, cubeWallPlayer,
        {}, cubeDirectCombat);
    cubeWallSession.Start(true);
    bool sawCubeProjectile = false;
    bool cubeExplodedAtGenerator = false;
    for (int step = 0; step < 1500 && !cubeExplodedAtGenerator; ++step) {
        cubeWallSession.Update(kStep, {}, 0.0f, 0.0f);
        sawCubeProjectile |= std::any_of(
            cubeWallSession.GetProjectiles().begin(),
            cubeWallSession.GetProjectiles().end(),
            [](const BattleProjectile& projectile) {
                return projectile.type == BattleProjectileType::CrystalCube;
            });
        for (const BattleVisualEvent& event : cubeWallSession.GetVisualEvents()) {
            cubeExplodedAtGenerator |= event.effect == BattleVisualEffect::Explosion &&
                event.position.z > DefenseLayout::kWallZ +
                    cubeDirectCombat.projectile.crystalCubeRadius + 0.1f;
        }
    }
    if (!sawCubeProjectile || !cubeExplodedAtGenerator ||
        cubeWallSession.GetGeneratorHitPoints() !=
            cubeDirectCombat.enemy.generatorHitPoints - 1) {
        std::puts("FAIL: Boss Crystal Cube did not damage the generator");
        return 1;
    }
    FirstPersonGame generatorCrystalPlayer(GameConfig{},
        {20.0f, 5.85f, 0.0f}, std::vector<FirstPersonTarget>{});
    CombatSession generatorCrystalSession(BattlePreviewKind::Boss,
        generatorCrystalPlayer, {}, crystalCombat);
    generatorCrystalSession.Start(true);
    bool generatorCrystalLaunched = false;
    for (int step = 0; step < 1500 &&
            generatorCrystalSession.GetGeneratorHitPoints() ==
                crystalCombat.enemy.generatorHitPoints; ++step) {
        generatorCrystalSession.Update(kStep, {}, 0.0f, 0.0f);
        generatorCrystalLaunched |= std::any_of(
            generatorCrystalSession.GetProjectiles().begin(),
            generatorCrystalSession.GetProjectiles().end(),
            [](const BattleProjectile& projectile) {
                return projectile.type == BattleProjectileType::CrystalSpike;
            });
    }
    if (!generatorCrystalLaunched ||
        generatorCrystalSession.GetGeneratorHitPoints() ==
            crystalCombat.enemy.generatorHitPoints) {
        std::puts("FAIL: Boss crystal never reached the defense generator");
        return 1;
    }
    FirstPersonGame attackPlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession attackSession(BattlePreviewKind::Practice, attackPlayer,
        {}, combat);
    GameInput attackCommand{};
    attackCommand.practiceCommand = PracticeCommand::BossSpawn;
    attackSession.Update(kStep, attackCommand, 0.0f, 0.0f);
    for (int step = 0; step < 120; ++step)
        attackSession.Update(kStep, {}, 0.0f, 0.0f);
    attackCommand.practiceCommand = PracticeCommand::BossConeCharge;
    attackSession.Update(kStep, attackCommand, 0.0f, 0.0f);
    bool activeBossHitbox = false;
    for (int step = 0; step < 360 && !activeBossHitbox; ++step) {
        attackSession.Update(kStep, {}, 0.0f, 0.0f);
        for (const BattleHitbox& hitbox : attackSession.GetHitboxes()) {
            if (hitbox.kind == BattleHitboxKind::BossAttack &&
                hitbox.radius > 0.0f &&
                std::isfinite(hitbox.previousCenter.x) &&
                std::isfinite(hitbox.center.x)) activeBossHitbox = true;
        }
    }
    attackSession.Reset();
    const auto resetHitboxes = attackSession.GetHitboxes();
    if (!activeBossHitbox || resetHitboxes.size() != 1 ||
        resetHitboxes.front().kind != BattleHitboxKind::DefenseGenerator) {
        std::puts("FAIL: active Boss hitbox or reset overlay state");
        return 1;
    }
    const auto practiceSnapshot = [&](int fps) {
        FirstPersonGame practicePlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
            std::vector<FirstPersonTarget>{});
        CombatSession practice(BattlePreviewKind::Practice, practicePlayer,
            {}, combat);
        FixedStepClock clock;
        FixedStepInputBuffer buffer;
        for (int frame = 0; frame < fps * 2; ++frame) {
            GameInput input{};
            if (frame == 0) input.practiceCommand = PracticeCommand::MissileUnits;
            buffer.QueueFrame(input, 0.0f, 0.0f);
            const int steps = clock.Advance(1.0 / fps);
            for (int step = 0; step < steps; ++step) {
                const SimulationStepInput fixed = buffer.ConsumeStep(steps - step);
                practice.Update(kStep, fixed.game, 0.0f, 0.0f);
            }
        }
        return std::pair{practice.GetEnemies().size(), practice.GetPhase()};
    };
    const auto practice30 = practiceSnapshot(30);
    const auto practice60 = practiceSnapshot(60);
    const auto practice120 = practiceSnapshot(120);
    if (practice30 != practice60 || practice60 != practice120 ||
        practice30.first != 2 || practice30.second != BattlePhase::Ready) {
        std::puts("FAIL: practice pattern differs by rendered FPS or entered battle flow");
        return 1;
    }
    if (!DefeatPracticeEnemyWithInput(30, combat) ||
        !DefeatPracticeEnemyWithInput(60, combat) ||
        !DefeatPracticeEnemyWithInput(120, combat)) {
        std::puts("FAIL: input-driven practice enemy hit differs by rendered FPS");
        return 1;
    }
    FirstPersonGame practiceHitPlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession practiceHit(BattlePreviewKind::Practice, practiceHitPlayer,
        {}, combat);
    GameInput shieldTest{};
    shieldTest.testProjectileHit.pressed = true;
    practiceHit.Update(kStep, shieldTest, 0.0f, 0.0f);
    const int shieldVisualCount = static_cast<int>(std::count_if(
        practiceHit.GetVisualEvents().begin(),
        practiceHit.GetVisualEvents().end(),
        [](const BattleVisualEvent& event) {
            return event.effect == BattleVisualEffect::ShieldHit &&
                event.shieldImpact == ShieldImpactState::TwoOrMoreRemaining;
        }));
    if (shieldVisualCount != 1 ||
        practiceHitPlayer.GetVitality().GetShieldLayers() != 2) {
        std::puts("FAIL: practice hit did not show one shield effect");
        return 1;
    }
    GameInput practiceHitInput{};
    practiceHitInput.practiceCommand = PracticeCommand::MissileUnit;
    practiceHit.Update(kStep, practiceHitInput, 0.0f, 0.0f);
    if (practiceHit.GetEnemies().size() != 1 ||
        !practiceHit.ApplyTargetDamage(practiceHit.GetEnemies().front().id, 1) ||
        !practiceHit.GetEnemies().front().defeated ||
        practiceHit.GetPhase() != BattlePhase::Ready) {
        std::puts("FAIL: practice enemy damage must work without entering battle flow");
        return 1;
    }
    practiceHitInput = {};
    practiceHitInput.practiceCommand = PracticeCommand::SingleMissile;
    practiceHit.Update(kStep, practiceHitInput, 0.0f, 0.0f);
    if (practiceHit.GetProjectiles().size() != 1 ||
        std::count(practiceHit.GetFeedbackEvents().begin(),
            practiceHit.GetFeedbackEvents().end(),
            BattleFeedbackEvent::ProjectileLaunched) != 0 ||
        !practiceHit.ApplyTargetDamage(
            practiceHit.GetProjectiles().front().id, 1,
            {BattleAttackType::Punch, {0.0f, 0.0f, 0.0f},
                {0.0f, 0.0f, 1.0f}}) ||
        std::count(practiceHit.GetFeedbackEvents().begin(),
            practiceHit.GetFeedbackEvents().end(),
            BattleFeedbackEvent::ProjectileExploded) != 1 ||
        std::count(practiceHit.GetFeedbackEvents().begin(),
            practiceHit.GetFeedbackEvents().end(),
            BattleFeedbackEvent::PunchImpact) != 1 ||
        practiceHit.GetProjectiles().front().age >= 0.0f) {
        std::puts("FAIL: practice projectile interception must apply damage");
        return 1;
    }
    const auto explosionCount = [&practiceHit]() {
        return std::count_if(practiceHit.GetVisualEvents().begin(),
            practiceHit.GetVisualEvents().end(),
            [](const BattleVisualEvent& event) {
                return event.effect == BattleVisualEffect::Explosion;
            });
    };
    if (explosionCount() != 1) {
        std::puts("FAIL: projectile intercept did not emit exactly one explosion");
        return 1;
    }
    BattleCombatConfig shieldCombat = combat;
    shieldCombat.projectile.missileRadius = 2.0f;
    FirstPersonGame shieldPlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession shieldSession(BattlePreviewKind::Practice, shieldPlayer,
        {}, shieldCombat);
    GameInput shieldCommand{};
    shieldCommand.practiceCommand = PracticeCommand::SingleMissile;
    shieldSession.Update(kStep, shieldCommand, 0.0f, 0.0f);
    int shieldExplosionCues = 0;
    for (int tick = 0; tick < 360 && shieldExplosionCues == 0; ++tick) {
        shieldSession.Update(kStep, {}, 0.0f, 0.0f);
        shieldExplosionCues += static_cast<int>(std::count(
            shieldSession.GetFeedbackEvents().begin(),
            shieldSession.GetFeedbackEvents().end(),
            BattleFeedbackEvent::ShieldedProjectileExploded));
    }
    if (shieldExplosionCues != 1 ||
        shieldPlayer.GetVitality().GetShieldLayers() != 2) {
        std::puts("FAIL: shield absorption did not select the quiet explosion");
        return 1;
    }
    practiceHit.Update(kStep, {}, 0.0f, 0.0f);
    if (explosionCount() != 0) {
        std::puts("FAIL: projectile intercept repeated its explosion");
        return 1;
    }
    practiceHitInput = {};
    practiceHitInput.practiceCommand = PracticeCommand::BossSpawn;
    practiceHit.Update(kStep, practiceHitInput, 0.0f, 0.0f);
    const int bossHitPoints = practiceHit.GetBoss()
        ? practiceHit.GetBoss()->GetHitPoints() : -1;
    if (bossHitPoints < 1 ||
        !practiceHit.ApplyTargetDamage("target_boss_core", 1,
            {BattleAttackType::RocketPunch, {0.0f, 0.0f, 0.0f},
                {0.0f, 0.0f, 1.0f}}) ||
        std::count(practiceHit.GetFeedbackEvents().begin(),
            practiceHit.GetFeedbackEvents().end(),
            BattleFeedbackEvent::RocketImpact) != 1 ||
        !practiceHit.GetBoss() ||
        practiceHit.GetBoss()->GetHitPoints() != bossHitPoints - 1) {
        std::puts("FAIL: practice Boss core must receive damage");
        return 1;
    }
    practiceHit.Reset();
    practiceHitInput.practiceCommand = PracticeCommand::MissileUnit;
    practiceHit.Update(kStep, practiceHitInput, 0.0f, 0.0f);
    if (practiceHit.GetEnemies().size() != 1 ||
        practiceHit.GetEnemies().front().defeated ||
        !practiceHit.ApplyTargetDamage(practiceHit.GetEnemies().front().id, 1) ||
        !practiceHit.GetEnemies().front().defeated ||
        practiceHit.GetPhase() != BattlePhase::Ready) {
        std::puts("FAIL: practice reset retained hit state or blocked a new enemy");
        return 1;
    }
    FirstPersonGame practiceBomberPlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession bomberPractice(BattlePreviewKind::Practice, practiceBomberPlayer, {}, combat);
    GameInput bomberInput{};
    bomberInput.practiceCommand = PracticeCommand::Bombers;
    bomberPractice.Update(kStep, bomberInput, 0.0f, 0.0f);
    for (int index = 0; index < 24; ++index)
        bomberPractice.Update(kStep, {}, 0.0f, 0.0f);
    const auto& practiceBombers = bomberPractice.GetEnemies();
    if (practiceBombers.size() != 2 ||
        std::abs(practiceBombers[0].rotation) > 0.0001f ||
        std::abs(practiceBombers[1].rotation - 3.14159265f) > 0.0001f ||
        practiceBombers[1].attackTimer <= practiceBombers[0].attackTimer) {
        std::puts("FAIL: Bomber practice rotation or staggered attack timing differs");
        return 1;
    }
    FirstPersonGame practicePlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession practice(BattlePreviewKind::Practice, practicePlayer, {}, combat);
    GameInput practiceInput{};
    practiceInput.practiceCommand = PracticeCommand::MissileUnits;
    practice.Update(kStep, practiceInput, 0.0f, 0.0f);
    practiceInput.practiceCommand = PracticeCommand::MixedProjectiles;
    practice.Update(kStep, practiceInput, 0.0f, 0.0f);
    for (int index = 0; index < 60; ++index)
        practice.Update(kStep, {}, 0.0f, 0.0f);
    if (practice.GetEnemies().size() != 2 || practice.GetProjectiles().empty() ||
        practice.GetPhase() != BattlePhase::Ready) {
        std::puts("FAIL: enemy and projectile practice patterns did not coexist");
        return 1;
    }
    practiceInput.practiceCommand = PracticeCommand::BossSpawn;
    practice.Update(kStep, practiceInput, 0.0f, 0.0f);
    if (!practice.GetBoss()) {
        std::puts("FAIL: practice Boss did not spawn");
        return 1;
    }
    for (int step = 0; step < 120; ++step)
        practice.Update(kStep, {}, 0.0f, 0.0f);
    if (!practice.GetBoss() ||
        practice.GetBoss()->GetMode() != BossMode::Idle) {
        std::puts("FAIL: practice Boss did not finish entrance");
        return 1;
    }
    FirstPersonGame burstPlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession burstSession(BattlePreviewKind::Practice, burstPlayer,
        {}, combat);
    GameInput burstCommand{};
    burstCommand.practiceCommand = PracticeCommand::BossSpawn;
    burstSession.Update(kStep, burstCommand, 0.0f, 0.0f);
    for (int step = 0; step < 120; ++step)
        burstSession.Update(kStep, {}, 0.0f, 0.0f);
    burstCommand.practiceCommand = PracticeCommand::BossSpreadBurst;
    burstSession.Update(kStep, burstCommand, 0.0f, 0.0f);
    int burstCues = 0;
    for (int step = 0; step < 240; ++step) {
        burstSession.Update(kStep, {}, 0.0f, 0.0f);
        burstCues += static_cast<int>(std::count(
            burstSession.GetFeedbackEvents().begin(),
            burstSession.GetFeedbackEvents().end(),
            BattleFeedbackEvent::BossSpreadBurstExploded));
    }
    if (burstCues != 1) {
        std::puts("FAIL: Boss Spread Burst did not emit one explosion sound");
        return 1;
    }
    practiceInput.practiceCommand = PracticeCommand::BossCycleNeedles;
    practice.Update(kStep, practiceInput, 0.0f, 0.0f);
    const auto countPoseCues = [&practice]() {
        return std::count(practice.GetFeedbackEvents().begin(),
            practice.GetFeedbackEvents().end(),
            BattleFeedbackEvent::BossNeedlePoseChanged);
    };
    if (practice.GetBoss()->GetNeedlePose() !=
            BossNeedlePose::NeedleStrike || countPoseCues() != 1) {
        std::puts("FAIL: practice needle pose did not emit one pose cue");
        return 1;
    }
    practiceInput.practiceCommand = PracticeCommand::BossBoxer;
    practice.Update(kStep, practiceInput, 0.0f, 0.0f);
    if (countPoseCues() != 0) {
        std::puts("FAIL: behavior change replayed the unchanged needle pose cue");
        return 1;
    }
    practiceInput = {};
    practiceInput.resetTarget.pressed = true;
    practice.Update(kStep, practiceInput, 0.0f, 0.0f);
    if (practice.GetBoss() || !practice.GetEnemies().empty() ||
        !practice.GetProjectiles().empty() ||
        practice.GetPhase() != BattlePhase::Ready) {
        std::puts("FAIL: practice reset retained test objects or changed flow");
        return 1;
    }
    FirstPersonGame chargePracticePlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession chargePractice(BattlePreviewKind::Practice, chargePracticePlayer,
        {}, combat);
    GameInput chargeInput{};
    chargeInput.practiceCommand = PracticeCommand::BossSpawn;
    chargePractice.Update(kStep, chargeInput, 0.0f, 0.0f);
    for (int step = 0; step < 120; ++step) {
        chargePractice.Update(kStep, {}, 0.0f, 0.0f);
    }
    const int shieldBeforeCharge =
        chargePractice.GetPlayerGame().GetVitality().GetShieldLayers();
    const int hitPointsBeforeCharge =
        chargePractice.GetPlayerGame().GetVitality().GetHitPoints();
    chargeInput.practiceCommand = PracticeCommand::BossConeCharge;
    chargePractice.Update(kStep, chargeInput, 0.0f, 0.0f);
    bool chargeReturnedToIdle = false;
    int chargeLaunchCues = 0;
    for (int step = 0; step < 240; ++step) {
        chargePractice.Update(kStep, {}, 0.0f, 0.0f);
        chargeLaunchCues += static_cast<int>(std::count(
            chargePractice.GetFeedbackEvents().begin(),
            chargePractice.GetFeedbackEvents().end(),
            BattleFeedbackEvent::BossChargeLaunched));
        if (chargePractice.GetBoss() &&
            chargePractice.GetBoss()->GetMode() == BossMode::Idle) {
            chargeReturnedToIdle = true;
            break;
        }
    }
    if (chargePractice.GetPlayerGame().GetVitality().GetShieldLayers() !=
            shieldBeforeCharge - 3 ||
        chargePractice.GetPlayerGame().GetVitality().GetHitPoints() !=
            hitPointsBeforeCharge ||
        !chargeReturnedToIdle || chargeLaunchCues != 1 ||
        !chargePractice.GetBoss() ||
        chargePractice.GetBoss()->GetMode() != BossMode::Idle) {
        std::puts("FAIL: Boss Charge tip did not hit once and end the sequence");
        return 1;
    }
    std::puts("PASS: fixed timing, Day1/Day2/Boss Clear, reset/countdown, Charge impact, Missile windup and Bomber");
    return 0;
}
