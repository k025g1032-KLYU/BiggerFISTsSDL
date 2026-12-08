#include "Data/BattleCombatConfig.h"
#include "Data/BattleAssetCatalog.h"
#include "Game/FirstPersonGame.h"
#include "Gameplay/Combat/CombatSession.h"
#include "Gameplay/Combat/EncounterConfig.h"
#include "Gameplay/Cockpit/CockpitPresentation.h"
#include "Gameplay/Tutorial/TutorialIntroPresentation.h"
#include "Gameplay/Player/FirstPersonTuning.h"
#include "Platform/FixedStepClock.h"
#include "Rendering/FirstPersonScenePresenter.h"
#include "World/DefenseLayout.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <numbers>
#include <string>
#include <string_view>

namespace {
constexpr float kStep = 1.0f / 60.0f;

struct ReplayResult {
    BattlePhase phase = BattlePhase::Ready;
    int wave = 0;
    int bossHitPoints = 0;
    int baseHitPoints = 0;
    int playerHitPoints = 0;
    int steps = 0;
    int attacksLaunched = 0;
};

bool VerifyDefensePresentationReset(BattleCombatConfig combat) {
    combat.enemy.generatorHitPoints = 1;
    FirstPersonGame player(GameConfig{}, {20.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession session(BattlePreviewKind::Practice, player, {}, combat);
    ModelScene scene;
    scene.models.front().id = "front_wall";
    ModelInstance generator;
    generator.id = "defense_generator";
    scene.models.push_back(generator);
    FirstPersonScenePresenter presenter(scene);
    BattleAssetCatalog assets;
    assets.Add("shield_three", ModelInstance{});
    assets.Add("explosion_flash", ModelInstance{});
    assets.Add("explosion_fire", ModelInstance{});
    assets.Add("explosion_smoke", ModelInstance{});
    GameInput input{};
    input.practiceCommand = PracticeCommand::SingleMissile;
    session.Update(kStep, input, 0.0f, 0.0f);
    for (int step = 0; step < 1500 &&
            session.GetDefenseState() == DefenseState::ShieldActive; ++step)
        session.Update(kStep, {}, 0.0f, 0.0f);
    if (session.GetDefenseState() != DefenseState::ShieldFading) {
        std::puts("FAIL: defense presentation test never reached shield fading");
        return false;
    }
    presenter.QueueVisualEvents(session.GetVisualEvents());
    presenter.Sync(player);
    presenter.SyncBattle(session, assets);
    const auto& breakModels = presenter.GetScene().models;
    const auto flash = std::find_if(breakModels.begin(), breakModels.end(),
        [](const ModelInstance& model) {
            return model.id.starts_with("battle_effect_") &&
                model.id.ends_with("_flash") &&
                std::abs(model.position.z -
                    (DefenseLayout::kWallZ + 0.5f)) <= 0.0001f;
        });
    if (flash == breakModels.end() ||
        flash->renderLayer != ModelRenderLayer::AdditiveEffect) {
        std::puts("FAIL: generator flash is missing or behind the shield wall");
        return false;
    }
    session.Update(kStep, {}, 0.0f, 0.0f);
    presenter.AdvanceVisualTime(kStep);
    presenter.QueueVisualEvents(session.GetVisualEvents());
    presenter.Sync(player);
    presenter.SyncBattle(session, assets, 1.0f);
    const ModelInstance* wave = FindModelById(presenter.GetScene(),
        "battle_defense_shockwave");
    if (!wave || wave->opacity <= 0.0f || wave->opacity >= 0.2f ||
        std::abs(wave->scale - session.GetDefenseShockwave().radius / 1.35f) >
            0.0001f || wave->position.z != DefenseLayout::kWallZ) {
        std::puts("FAIL: the low-opacity shockwave model did not follow simulation radius");
        return false;
    }
    for (int step = 0; step < 1500 &&
            session.GetDefenseState() != DefenseState::BaseExposed; ++step)
        session.Update(kStep, {}, 0.0f, 0.0f);
    if (session.GetDefenseState() != DefenseState::BaseExposed) return false;
    presenter.Sync(player);
    presenter.SyncBattle(session, assets);
    if (FindModelById(presenter.GetScene(), "front_wall")->opacity != 0.0f ||
        FindModelById(presenter.GetScene(), "defense_generator")->scaleAxes.x != 0.0f)
        return false;

    // Reuse the same presenter, as a new Tutorial does after returning to Title.
    presenter.ClearDynamic();
    presenter.Sync(player);
    presenter.SyncTutorial(player, assets, false);
    const ModelInstance* wall = FindModelById(presenter.GetScene(), "front_wall");
    const ModelInstance* restored = FindModelById(presenter.GetScene(), "defense_generator");
    if (wall->opacity != 1.0f || wall->transparent || restored->opacity != 1.0f ||
        restored->scaleAxes.x != 1.0f) return false;

    session.Reset();
    presenter.Sync(player);
    presenter.SyncBattle(session, assets);
    return FindModelById(presenter.GetScene(), "front_wall")->opacity == 1.0f &&
        FindModelById(presenter.GetScene(), "defense_generator")->scaleAxes.x == 1.0f;
}

bool VerifyChargeFlameStopsOnDefeat(const BattleCombatConfig& combat) {
    FirstPersonGame player(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession session(BattlePreviewKind::Practice, player, {}, combat);
    BattleAssetCatalog assets;
    assets.Add("charge_unit", ModelInstance{});
    assets.Add("flame", ModelInstance{});
    FirstPersonScenePresenter presenter(ModelScene{});
    const auto spawn = [&] {
        GameInput input{};
        input.practiceCommand = PracticeCommand::ChargeUnit;
        session.Update(kStep, input, 0.0f, 0.0f);
    };
    const auto waitForFlame = [&] {
        for (int tick = 0; tick < 1200; ++tick) {
            for (const BattleEnemy& enemy : session.GetEnemies()) {
                if (enemy.type != BattleEnemyType::ChargeUnit ||
                    enemy.defeated ||
                    enemy.chargeState != BattleEnemy::ChargeState::Charging)
                    continue;
                presenter.SyncBattle(session, assets);
                if (FindModelById(presenter.GetScene(),
                        "battle_" + enemy.id + "_flame"))
                    return enemy.id;
            }
            session.Update(kStep, {}, 0.0f, 0.0f);
        }
        return std::string{};
    };
    spawn();
    const std::string firstId = waitForFlame();
    if (firstId.empty() || !session.ApplyTargetDamage(firstId, 1))
        return false;
    presenter.SyncBattle(session, assets);
    if (!FindModelById(presenter.GetScene(), "battle_" + firstId) ||
        FindModelById(presenter.GetScene(),
            "battle_" + firstId + "_flame"))
        return false;
    session.Reset();
    spawn();
    return !waitForFlame().empty();
}

bool VerifyTutorialIntroPresentation() {
    FirstPersonGame player(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    player.BeginTutorialBaseBriefing();
    if (player.GetCamera().GetTarget().z <= player.GetCamera().GetPosition().z ||
        player.GetPlayer().GetBodyYaw() != 0.0f) return false;
    TutorialIntroPresentation intro;
    intro.Start();
    for (int tick = 0; tick <
            TutorialIntroPresentation::kBaseVoiceStartTick + 24; ++tick)
        intro.Update();
    player.SetTutorialBaseBriefingProgress(intro.GetBaseFacingProgress());
    const Vector3 halfway = player.GetCamera().GetTarget();
    if (halfway.x <= player.GetCamera().GetPosition().x ||
        std::abs(halfway.z - player.GetCamera().GetPosition().z) > 0.0001f)
        return false;
    for (int tick = TutorialIntroPresentation::kBaseVoiceStartTick + 24;
            tick < TutorialIntroPresentation::kBaseTurnEndTick; ++tick)
        intro.Update();
    player.SetTutorialBaseBriefingProgress(intro.GetBaseFacingProgress());
    if (player.GetCamera().GetTarget().z >= player.GetCamera().GetPosition().z ||
        player.GetPlayer().GetBodyYaw() != 0.0f) return false;
    ModelScene scene;
    scene.models.front().id = "front_wall";
    scene.models.front().transparent = true;
    ModelInstance generator;
    generator.id = "defense_generator";
    generator.position = {0.0f, 4.65f, -16.0f};
    scene.models.push_back(generator);
    FirstPersonScenePresenter presenter(scene);
    BattleAssetCatalog assets;
    intro.Start();
    presenter.Sync(player);
    presenter.SyncTutorial(player, assets, false);
    presenter.ApplyTutorialIntro(intro);
    const ModelInstance* rising = FindModelById(presenter.GetScene(),
        "defense_generator");
    const ModelInstance* shield = FindModelById(presenter.GetScene(),
        "front_wall");
    if (!rising || !shield || std::abs(rising->position.y + 1.35f) > 0.0001f ||
        shield->opacity != 0.0f) return false;
    for (int tick = 0; tick <
            TutorialIntroPresentation::kRiseEndTick + 60; ++tick)
        intro.Update();
    presenter.Sync(player);
    presenter.SyncTutorial(player, assets, false);
    presenter.ApplyTutorialIntro(intro);
    rising = FindModelById(presenter.GetScene(), "defense_generator");
    shield = FindModelById(presenter.GetScene(), "front_wall");
    if (std::abs(rising->position.y - 4.65f) > 0.0001f ||
        shield->opacity <= 0.0f || shield->opacity >= 1.0f) return false;
    intro.Reset();
    presenter.Sync(player);
    presenter.SyncTutorial(player, assets, false);
    rising = FindModelById(presenter.GetScene(), "defense_generator");
    shield = FindModelById(presenter.GetScene(), "front_wall");
    return std::abs(rising->position.y - 4.65f) < 0.0001f &&
        shield->opacity == 1.0f;
}

bool VerifySkippedTutorialHandoff(const std::filesystem::path& configDirectory) {
    using Intro = TutorialIntroPresentation;
    for (const float offset : {1.7f, 5.0f}) {
        BattleCombatConfig combat;
        std::string error;
        if (!LoadBattleCombatConfig(configDirectory, combat, error, offset))
            return false;
        const Vector3 generatorPosition = DefenseLayout::GeneratorPosition(offset);
        for (const int skipTick : {Intro::kRiseStartTick - 1,
                Intro::kRiseStartTick + 90, Intro::kRiseEndTick + 60}) {
            FirstPersonGame player(GameConfig{}, {0.0f, 4.15f + offset, 0.0f},
                std::vector<FirstPersonTarget>{});
            player.Update(kStep, {}, 240.0f, 48.0f);
            const float bodyYaw = player.GetPlayer().GetBodyYaw();
            player.BeginTutorialBaseBriefing();
            Intro intro;
            intro.Start();
            for (int tick = 0; tick < skipTick; ++tick) intro.Update();
            player.SetTutorialBaseBriefingProgress(intro.GetBaseFacingProgress());
            if (skipTick == Intro::kRiseEndTick + 60) {
                player.BeginTutorialCockpitAlignment();
                if (player.GetCamera().GetControlMode() !=
                        CameraControlMode::AligningToDriving) return false;
            }

            ModelScene scene;
            scene.models.front().id = "front_wall";
            ModelInstance generator;
            generator.id = "defense_generator";
            generator.position = generatorPosition;
            scene.models.push_back(generator);
            FirstPersonScenePresenter presenter(scene);
            BattleAssetCatalog assets;
            presenter.SyncTutorial(player, assets, false);
            presenter.ApplyTutorialIntro(intro);

            intro.Reset();
            player.SnapToDrivingView();
            CombatSession practice(BattlePreviewKind::Practice, player, {}, combat);
            presenter.Sync(player);
            presenter.SyncBattle(practice, assets);

            const auto hitboxes = practice.GetHitboxes();
            const auto hitbox = std::find_if(hitboxes.begin(), hitboxes.end(),
                [](const BattleHitbox& item) {
                    return item.kind == BattleHitboxKind::DefenseGenerator;
                });
            const auto* model = FindModelById(presenter.GetScene(), generator.id);
            const auto* wall = FindModelById(presenter.GetScene(), "front_wall");
            if (hitbox == hitboxes.end() || !model || !wall ||
                model->position.x != hitbox->center.x ||
                model->position.y != hitbox->center.y ||
                model->position.z != hitbox->center.z || wall->opacity != 1.0f ||
                !player.GetCamera().ShouldBodyFollowCamera() ||
                player.GetCamera().GetYaw() != bodyYaw ||
                player.GetCamera().GetPitch() != 0.0f) return false;
            player.Update(kStep, {}, 120.0f, 0.0f);
            if (player.GetPlayer().GetBodyYaw() == bodyYaw) return false;
        }
    }
    return true;
}

bool VerifyCockpitMount() {
    FirstPersonGame player(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    BattleAssetCatalog assets;
    ModelInstance prototype{};
    prototype.meshIndex = 1;
    prototype.scaleAxes = {2.4f, 1.8f, 2.8f};
    prototype.position = {0.0f, 0.0f, 0.0f};
    assets.Add("cockpit", prototype);
    prototype.meshIndex = 2;
    assets.Add("cockpit_bodyless", prototype);
    FirstPersonScenePresenter presenter(ModelScene{});
    const auto check = [&](CockpitActivation activation, bool emergency,
            float expectedHeight) {
        for (bool bodyless : {false, true}) {
            presenter.Sync(player);
            presenter.SyncCockpit(player, assets, true, activation,
                false, emergency, bodyless);
            const ModelScene& scene = presenter.GetScene();
            const ModelInstance* cockpit = FindModelById(scene, "fullgame_cockpit");
            const ModelInstance* helmet = FindModelById(scene, "fullgame_helmet");
            if (!cockpit || helmet || cockpit->meshIndex != (bodyless ? 2u : 1u) ||
                std::abs(scene.cameraPosition.y - expectedHeight) >= 0.0001f ||
                std::abs(cockpit->position.y - expectedHeight) >= 0.0001f ||
                std::abs(cockpit->position.z) >= 0.0001f ||
                cockpit->scaleAxes.x != 2.4f || cockpit->scaleAxes.y != 1.8f ||
                cockpit->scaleAxes.z != 2.8f ||
                cockpit->lightingMode != ModelLightingMode::CockpitInterior ||
                std::abs((scene.cameraTarget.y - scene.cameraPosition.y) -
                    (player.GetCamera().GetTarget().y -
                        player.GetCamera().GetPosition().y)) >= 0.0001f)
                return false;
        }
        return true;
    };
    return check({0.0f, 0.0f, 0.0f, 0.0f}, false, 2.95f) &&
        check({0.5f, 0.25f, 0.5f, 0.5f}, false, 4.325f) &&
        check({}, false, 5.85f) &&
        check({0.0f, 0.0f, 0.0f, 0.0f}, true, 5.20f) &&
        check({}, true, 5.85f) &&
        ([&] {
            presenter.Sync(player);
            presenter.SyncCockpit(player, assets, true, {}, true, false, true);
            return !FindModelById(presenter.GetScene(), "fullgame_cockpit") &&
                !FindModelById(presenter.GetScene(), "fullgame_helmet");
        }());
}

bool VerifyTutorialProjectileModel() {
    FirstPersonGame player(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    if (!player.SpawnTarget({"target_tutorial_missile",
            {0.0f, 4.2f, 18.0f}, 1, {}, false, 0.45f,
            1.0f, TargetDisplayKind::Projectile})) return false;
    BattleAssetCatalog assets;
    ModelInstance target{};
    target.meshIndex = 41;
    ModelInstance missile{};
    missile.meshIndex = 42;
    ModelInstance flame{};
    flame.meshIndex = 43;
    assets.Add("tutorial_target", target);
    assets.Add("missile", missile);
    assets.Add("flame", flame);
    assets.SetPose("tutorial_target", {1.0f, 1.0f, 1.0f}, {}, {});
    assets.SetPose("flame", {1.0f, 1.0f, 1.0f}, {}, {});
    FirstPersonScenePresenter presenter(ModelScene{});
    presenter.Sync(player);
    for (const Vector3 direction : {Vector3{0.0f, 0.0f, -1.0f},
            Vector3{1.0f, -0.2f, 0.0f}, Vector3{-1.0f, -0.2f, 0.0f},
            Vector3{0.7f, 0.0f, 0.7f}}) {
        Vector3 unit{};
        if (!TryNormalizeVector(direction, unit)) return false;
        // Newly spawned targets have identical current and previous positions.
        presenter.SyncTutorial(player, assets, false, unit);
        const ModelScene& scene = presenter.GetScene();
        const ModelInstance* body = FindModelById(scene,
            "tutorial_target_tutorial_missile");
        const ModelInstance* tail = FindModelById(scene, "tutorial_missile_tail");
        Matrix4x4 bodyWorld{};
        Matrix4x4 tailWorld{};
        if (!body || body->meshIndex != 41 ||
            std::abs(body->scale - 0.45f / 1.25f) > 0.0001f ||
            !tail || tail->meshIndex != 43 || tail->renderLayer != ModelRenderLayer::World ||
            !TryBuildModelWorldTransform(scene, *body, bodyWorld) ||
            !TryBuildModelWorldTransform(scene, *tail, tailWorld)) return false;
        const auto& noseAxis = bodyWorld.elements[2];
        const auto& flameAxis = tailWorld.elements[1];
        const Vector3 tailOffset = SubtractVectors(tail->position, body->position);
        if (DotVectors({-noseAxis[0], -noseAxis[1], -noseAxis[2]}, unit) <
                body->scale - 0.0001f ||
            DotVectors({flameAxis[0], flameAxis[1], flameAxis[2]}, unit) >
                -tail->scaleAxes.y + 0.0001f ||
            std::abs(DotVectors(tailOffset, unit) + 0.663f) > 0.0001f)
            return false;
    }
    presenter.SyncTutorial(player, assets, false);
    return !FindModelById(presenter.GetScene(), "tutorial_missile_tail");
}

bool VerifyTutorialVisualEffects() {
    FirstPersonGame player(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    BattleAssetCatalog assets;
    ModelInstance blueShield{};
    blueShield.meshIndex = 11;
    ModelInstance yellowShield{};
    yellowShield.meshIndex = 12;
    ModelInstance redShield{};
    redShield.meshIndex = 13;
    assets.Add("shield_three", blueShield);
    assets.Add("shield_two", yellowShield);
    assets.Add("shield_one", redShield);
    for (const char* key : {"explosion_flash", "explosion_fire",
            "explosion_smoke"}) assets.Add(key, ModelInstance{});
    FirstPersonScenePresenter presenter(ModelScene{});
    presenter.QueueVisualEvents({
        {BattleVisualEffect::ShieldHit, player.GetPlayer().GetPosition(), 1.0f,
            ShieldImpactState::TwoOrMoreRemaining},
        {BattleVisualEffect::ShieldHit, player.GetPlayer().GetPosition(), 1.0f,
            ShieldImpactState::OneRemaining},
        {BattleVisualEffect::ShieldHit, player.GetPlayer().GetPosition(), 1.0f,
            ShieldImpactState::Broken},
        {BattleVisualEffect::Explosion, {0.0f, 4.2f, 8.0f}, 0.55f}});
    presenter.SyncTutorial(player, assets, false);
    const ModelScene& scene = presenter.GetScene();
    const ModelInstance* blue = FindModelById(scene, "battle_effect_1");
    const ModelInstance* yellow = FindModelById(scene, "battle_effect_2");
    const ModelInstance* red = FindModelById(scene, "battle_effect_3");
    const ModelInstance* explosion = FindModelById(scene, "battle_effect_4_flash");
    if (!blue || !yellow || !red || !explosion ||
        blue->meshIndex != 11 || yellow->meshIndex != 12 ||
        red->meshIndex != 13 ||
        blue->renderLayer != ModelRenderLayer::AdditiveEffect ||
        yellow->renderLayer != ModelRenderLayer::AdditiveEffect ||
        red->renderLayer != ModelRenderLayer::AdditiveEffect ||
        explosion->renderLayer != ModelRenderLayer::AdditiveEffect) return false;
    presenter.AdvanceVisualTime(1.0);
    presenter.SyncTutorial(player, assets, false);
    return !FindModelById(presenter.GetScene(), "battle_effect_1") &&
        !FindModelById(presenter.GetScene(), "battle_effect_2") &&
        !FindModelById(presenter.GetScene(), "battle_effect_3") &&
        !FindModelById(presenter.GetScene(), "battle_effect_4_flash");
}

bool VerifyCrystalPresentation(const BattleCombatConfig& combat) {
    BattleCombatConfig crystalCombat = combat;
    crystalCombat.boss.idleDecisionInterval = 100.0f;
    crystalCombat.boss.crystalSpikeInitialDelay = 0.05f;
    crystalCombat.boss.crystalSpikeInterval = 100.0f;
    crystalCombat.boss.crystalCubeInitialDelay = 0.05f;
    crystalCombat.boss.crystalCubeInterval = 100.0f;
    FirstPersonGame player(GameConfig{}, {20.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession session(BattlePreviewKind::Boss, player, {}, crystalCombat);
    session.Start(true);
    BattleAssetCatalog assets;
    for (const char* key : {"boss_core", "boss_cone_left",
            "boss_cone_right", "boss_cone_lower",
            "boss_crystal_spike", "boss_crystal_cube"}) {
        ModelInstance model{};
        if (std::string_view(key) == "boss_crystal_spike")
            model.meshIndex = 41;
        else if (std::string_view(key) == "boss_crystal_cube")
            model.meshIndex = 42;
        assets.Add(key, model);
    }
    FirstPersonScenePresenter presenter(ModelScene{});
    presenter.SyncBattle(session, assets);
    for (const char* id : {"battle_boss_spike_slot_0",
            "battle_boss_cube_slot_0"}) {
        const ModelInstance* halo = FindModelById(presenter.GetScene(), id);
        if (!halo || !halo->transparent ||
            halo->colorTint.x != 1.0f || halo->colorTint.y != 1.0f ||
            halo->colorTint.z != 1.0f) return false;
    }
    bool sawSpike = false;
    bool sawCube = false;
    bool sawCubeRise = false;
    bool sawCubeDisappear = false;
    float previousCubeProgress = 0.0f;
    for (int tick = 0; tick < 700 && (!sawSpike || !sawCube); ++tick) {
        session.Update(kStep, {}, 0.0f, 0.0f);
        presenter.SyncBattle(session, assets);
        const BattleBoss* boss = session.GetBoss();
        if (!boss) return false;
        const BossCrystalSlot& cubeSlot = boss->GetCubeSlots()[0];
        const ModelInstance* haloCube = FindModelById(presenter.GetScene(),
            "battle_boss_cube_slot_0");
        if (cubeSlot.launchTime > 0.0f) {
            const BossVisualPose pose = boss->GetVisualPose();
            const float angle = pose.crystalAngle +
                std::numbers::pi_v<float> * 0.25f;
            const float baseY = std::sin(angle) *
                crystalCombat.boss.crystalHaloRadius * 0.76f;
            const float expectedY = std::min(
                crystalCombat.boss.crystalExitWorldY - boss->GetPosition().y,
                baseY + cubeSlot.launchTime *
                    crystalCombat.boss.crystalLaunchSpeed);
            if (!haloCube || haloCube->meshIndex != 42 ||
                !haloCube->parentWorld ||
                std::abs(haloCube->position.y - expectedY) > 0.001f) {
                std::puts("FAIL: Cube halo missing or not rising with its launch slot");
                return false;
            }
            sawCubeRise |= cubeSlot.launchTime > 0.35f &&
                cubeSlot.launchTime < 0.75f &&
                cubeSlot.launchTime > previousCubeProgress;
            previousCubeProgress = cubeSlot.launchTime;
        } else if (previousCubeProgress > 0.0f &&
            cubeSlot.reloadTime > 0.0f) {
            if (haloCube) {
                std::puts("FAIL: launched Cube remained in the halo during reload");
                return false;
            }
            sawCubeDisappear = true;
        }
        for (const BattleProjectile& projectile : session.GetProjectiles()) {
            if (projectile.type != BattleProjectileType::CrystalSpike &&
                projectile.type != BattleProjectileType::CrystalCube) continue;
            const ModelInstance* model = FindModelById(presenter.GetScene(),
                "battle_" + projectile.id);
            const Vector3 expected = projectile.type ==
                BattleProjectileType::CrystalSpike
                ? Vector3{0.92f, 0.76f, 1.0f}
                : Vector3{0.62f, 0.92f, 1.0f};
            const std::size_t expectedMesh = projectile.type ==
                BattleProjectileType::CrystalSpike ? 41u : 42u;
            if (!model || model->meshIndex != expectedMesh ||
                !model->transparent ||
                model->renderLayer != ModelRenderLayer::World ||
                model->colorTint.x != expected.x ||
                model->colorTint.y != expected.y ||
                model->colorTint.z != expected.z) return false;
            sawSpike |= projectile.type == BattleProjectileType::CrystalSpike;
            sawCube |= projectile.type == BattleProjectileType::CrystalCube;
        }
    }
    return sawSpike && sawCube && sawCubeRise && sawCubeDisappear;
}

bool VerifyPracticeBossFinalEffect(const BattleCombatConfig& combat) {
    FirstPersonGame player(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession session(BattlePreviewKind::Practice, player, {}, combat);
    GameInput spawn{};
    spawn.practiceCommand = PracticeCommand::BossSpawn;
    session.Update(kStep, spawn, 0.0f, 0.0f);
    if (!session.GetBoss()) return false;
    BattleAssetCatalog assets;
    for (const char* key : {"boss_core", "boss_cone_left",
            "boss_cone_right", "boss_cone_lower", "explosion_flash",
            "explosion_fire", "explosion_smoke", "boss_crystal_spike",
            "boss_crystal_cube"}) {
        assets.Add(key, ModelInstance{});
    }
    FirstPersonScenePresenter presenter(ModelScene{});
    presenter.SyncBattle(session, assets);
    if (!FindModelById(presenter.GetScene(), "battle_boss_core")) {
        std::puts("FAIL: practice Boss core was not visible before defeat");
        return false;
    }
    if (!session.ApplyTargetDamage("target_boss_core",
            session.GetBoss()->GetHitPoints())) {
        std::puts("FAIL: practice Boss core rejected the first hit");
        return false;
    }
    for (int tick = 0; tick < 600; ++tick) {
        session.Update(kStep, {}, 0.0f, 0.0f);
        for (const BattleProjectile& projectile : session.GetProjectiles())
            session.ApplyTargetDamage(projectile.id, 1);
    }
    GameInput restartBarrage{};
    restartBarrage.practiceCommand = PracticeCommand::BossFullBarrage;
    session.Update(kStep, restartBarrage, 0.0f, 0.0f);
    if (!session.ApplyTargetDamage("target_boss_core", 1)) return false;
    const std::vector<BattleHitbox> defeatHitboxes = session.GetHitboxes();
    if (std::any_of(defeatHitboxes.begin(),
            defeatHitboxes.end(), [](const BattleHitbox& hitbox) {
                return hitbox.kind == BattleHitboxKind::BossAttack ||
                    hitbox.kind == BattleHitboxKind::BossCore;
            })) {
        std::puts("FAIL: Boss kept a collision hitbox after defeat");
        return false;
    }
    const BattleBoss* defeatedBoss = session.GetBoss();
    const bool hasReadyCrystal = std::any_of(
        defeatedBoss->GetSpikeSlots().begin(),
        defeatedBoss->GetSpikeSlots().end(),
        [](const BossCrystalSlot& slot) {
            return !slot.consumed && slot.reloadTime <= 0.0f;
        }) || std::any_of(defeatedBoss->GetCubeSlots().begin(),
            defeatedBoss->GetCubeSlots().end(),
            [](const BossCrystalSlot& slot) {
                return !slot.consumed && slot.reloadTime <= 0.0f;
            });
    presenter.SyncBattle(session, assets);
    const bool hasDefeatHalo = std::any_of(
        presenter.GetScene().models.begin(),
        presenter.GetScene().models.end(), [](const ModelInstance& model) {
            return model.id.starts_with("battle_boss_spike_slot_") ||
                model.id.starts_with("battle_boss_cube_slot_");
        });
    if (!hasReadyCrystal || !hasDefeatHalo) {
        std::printf("FAIL: Boss halo disappeared at the start of defeat (ready=%d shown=%d)\n",
            hasReadyCrystal, hasDefeatHalo);
        return false;
    }
    int finalExplosions = 0;
    bool sawFinalEffect = false;
    for (int tick = 0; tick < 600; ++tick) {
        session.Update(kStep, {}, 0.0f, 0.0f);
        presenter.AdvanceVisualTime(kStep);
        const auto& events = session.GetVisualEvents();
        bool finalEventThisTick = false;
        for (const BattleVisualEvent& event : events) {
            if (event.effect == BattleVisualEffect::Explosion &&
                event.scale > 3.0f) {
                ++finalExplosions;
                finalEventThisTick = true;
            }
        }
        presenter.QueueVisualEvents(events);
        presenter.SyncBattle(session, assets);
        if (session.GetBoss()->GetMode() == BossMode::Defeated) {
            sawFinalEffect |= finalEventThisTick &&
                std::any_of(presenter.GetScene().models.begin(),
                    presenter.GetScene().models.end(),
                    [](const ModelInstance& model) {
                        return model.id.starts_with("battle_effect_") &&
                            model.scale > 1.0f;
                    });
            if (FindModelById(presenter.GetScene(), "battle_boss_core") ||
                FindModelById(presenter.GetScene(), "battle_boss_left_cone") ||
                session.GetPhase() != BattlePhase::Ready) {
                std::puts("FAIL: defeated practice Boss still blocks its explosion");
                return false;
            }
        }
    }
    const bool effectsExpired = std::none_of(presenter.GetScene().models.begin(),
        presenter.GetScene().models.end(), [](const ModelInstance& model) {
            return model.id.starts_with("battle_effect_");
        });
    return finalExplosions == 1 && sawFinalEffect && effectsExpired;
}

bool VerifyEnemyInterpolation(const BattleCombatConfig& combat) {
    FirstPersonGame player(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession session(BattlePreviewKind::MissileUnit, player, {}, combat);
    session.Start(true);
    BattleAssetCatalog assets;
    ModelInstance prototype{};
    prototype.initialXDegrees = 0.0f;
    prototype.initialYDegrees = 0.0f;
    prototype.initialZDegrees = 0.0f;
    prototype.rotationXDegreesPerSecond = 0.0f;
    prototype.rotationYDegreesPerSecond = 0.0f;
    assets.Add("missile_unit", prototype);
    assets.Add("missile", prototype);
    FirstPersonScenePresenter presenter(ModelScene{});
    bool enemyChecked = false;
    for (int tick = 0; tick < 300; ++tick) {
        session.Update(kStep, {}, 0.0f, 0.0f);
        const BattleEnemy& enemy = session.GetEnemies().front();
        if (!enemy.deployed ||
            std::abs(enemy.visualYaw - enemy.previousVisualYaw) < 0.00001f ||
            std::abs(enemy.position.x - enemy.previousPosition.x) < 0.00001f)
            continue;
        for (float alpha : {0.0f, 0.5f, 1.0f}) {
            presenter.SyncBattle(session, assets, alpha);
            const ModelInstance* model = FindModelById(
                presenter.GetScene(), "battle_" + enemy.id);
            const float expectedX = enemy.previousPosition.x +
                (enemy.position.x - enemy.previousPosition.x) * alpha;
            const float expectedYaw = enemy.previousVisualYaw +
                std::remainder(enemy.visualYaw - enemy.previousVisualYaw,
                    2.0f * 3.14159265f) * alpha;
            if (!model || std::abs(model->position.x - expectedX) > 0.001f ||
                std::abs(model->initialYDegrees -
                    expectedYaw * 180.0f / 3.14159265f) > 0.02f)
                return false;
        }
        enemyChecked = true;
        break;
    }
    if (!enemyChecked) return false;
    for (int tick = 0; tick < 900; ++tick) {
        session.Update(kStep, {}, 0.0f, 0.0f);
        for (const BattleProjectile& projectile : session.GetProjectiles()) {
            if (projectile.type != BattleProjectileType::BaseAttackMissile ||
                std::abs(projectile.direction.x -
                    projectile.previousDirection.x) < 0.00001f) continue;
            for (float alpha : {0.0f, 0.5f, 1.0f}) {
                presenter.SyncBattle(session, assets, alpha);
                const ModelInstance* model = FindModelById(
                    presenter.GetScene(), "battle_" + projectile.id);
                const float expectedX = projectile.previousPosition.x +
                    (projectile.position.x -
                        projectile.previousPosition.x) * alpha;
                const Vector3 direction{
                    projectile.previousDirection.x +
                        (projectile.direction.x -
                            projectile.previousDirection.x) * alpha,
                    0.0f,
                    projectile.previousDirection.z +
                        (projectile.direction.z -
                            projectile.previousDirection.z) * alpha};
                const float expectedYaw = (std::atan2(direction.x,
                    direction.z) + 3.14159265f) * 180.0f / 3.14159265f;
                if (!model ||
                    std::abs(model->position.x - expectedX) > 0.001f ||
                    std::abs(model->initialYDegrees - expectedYaw) > 0.02f)
                    return false;
            }
            return true;
        }
    }
    return false;
}

bool VerifyBossWindupEffects(const BattleCombatConfig& combat) {
    FirstPersonGame player(GameConfig{}, {0.0f, 5.85f, 5.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession battle(BattlePreviewKind::Practice, player, {}, combat);
    FirstPersonScenePresenter presenter(ModelScene{});
    BattleAssetCatalog assets;
    for (const char* key : {"boss_core", "boss_cone_left", "boss_cone_right",
            "boss_cone_lower", "explosion_flash", "boss_charge_ring"})
        assets.Add(key, ModelInstance{});
    const auto update = [&](PracticeCommand command = PracticeCommand::None) {
        GameInput input{};
        input.practiceCommand = command;
        battle.Update(kStep, input, 0.0f, 0.0f);
    };
    const auto sync = [&] {
        presenter.Sync(player);
        presenter.SyncBattle(battle, assets, 1.0f);
    };
    const auto find = [&](std::string_view id) {
        return FindModelById(presenter.GetScene(), id);
    };
    update(PracticeCommand::BossSpawn);
    for (int tick = 0; tick < 600 &&
            battle.GetBoss()->GetMode() == BossMode::Entrance; ++tick) update();
    update(PracticeCommand::BossNeedleCombo);
    const auto& needleEvents = battle.GetFeedbackEvents();
    if (std::count(needleEvents.begin(), needleEvents.end(),
            BattleFeedbackEvent::BossNeedleStarted) != 1 ||
        std::count(needleEvents.begin(), needleEvents.end(),
            BattleFeedbackEvent::BossTransmissionOpened) != 1) return false;
    for (int tick = 0; tick < 59; ++tick) update();
    sync();
    const auto* left = find("battle_boss_left_cone");
    const auto* right = find("battle_boss_right_cone");
    const auto* lower = find("battle_boss_lower_cone");
    if (!left || !right || !lower ||
        !(left->colorTint.y < right->colorTint.y &&
            right->colorTint.y < lower->colorTint.y) ||
        find("battle_boss_needle_windup_1") ||
        battle.GetBoss()->GetSpecialReleaseElapsed())
        return false;
    int dashSounds = 0;
    for (int tick = 0; tick < 76; ++tick) {
        update();
        const auto& currentEvents = battle.GetFeedbackEvents();
        dashSounds += static_cast<int>(std::count(currentEvents.begin(),
            currentEvents.end(), BattleFeedbackEvent::BossNeedleDashLaunched));
        if (std::count(currentEvents.begin(), currentEvents.end(),
                BattleFeedbackEvent::BossTransmissionOpened) != 0) return false;
    }
    if (dashSounds != 1) return false;

    update(PracticeCommand::BossFullBarrage);
    const auto& events = battle.GetFeedbackEvents();
    if (std::count(events.begin(), events.end(),
            BattleFeedbackEvent::BossBarrageStarted) != 1) return false;
    sync();
    if (find("battle_boss_barrage_ring")) return false;
    for (int tick = 0; tick < 250 && !battle.GetBoss()->GetSpecialReleaseElapsed(); ++tick)
        update();
    const auto& releaseEvents = battle.GetFeedbackEvents();
    if (std::count(releaseEvents.begin(), releaseEvents.end(),
            BattleFeedbackEvent::BossBarrageReleased) != 1 ||
        std::count(releaseEvents.begin(), releaseEvents.end(),
            BattleFeedbackEvent::BossTransmissionOpened) != 1) return false;
    sync();
    const auto* ring = find("battle_boss_barrage_ring");
    if (!ring || ring->lightingMode != ModelLightingMode::Unlit) return false;
    if (std::abs(ring->scale - 1.95f) > 0.002f) return false;
    for (int tick = 0; tick < 24; ++tick) update();
    sync();
    ring = find("battle_boss_barrage_ring");
    if (!ring || std::abs(ring->scale - 3.2f) > 0.002f) return false;
    for (int tick = 0; tick < 60; ++tick) update();
    sync();
    ring = find("battle_boss_barrage_ring");
    if (!ring || std::abs(ring->scale - 3.9f) > 0.002f) return false;
    int repeatedReleases = 0;
    float lastBarrageScale = ring->scale;
    for (int tick = 0; tick < 560 &&
            !battle.GetBoss()->DidBeginChargeThisStep(); ++tick) {
        update();
        const auto& currentEvents = battle.GetFeedbackEvents();
        repeatedReleases += static_cast<int>(std::count(currentEvents.begin(),
            currentEvents.end(), BattleFeedbackEvent::BossBarrageReleased));
        repeatedReleases += static_cast<int>(std::count(currentEvents.begin(),
            currentEvents.end(), BattleFeedbackEvent::BossTransmissionOpened));
        const auto state = battle.GetBoss()->GetBarrageRing();
        if (!state || state->radius > 6.35f) return false;
        if (battle.GetBoss()->GetMode() == BossMode::FullBarrage)
            lastBarrageScale = state->radius;
        else if (std::abs(state->radius - lastBarrageScale) > 0.002f)
            return false;
    }
    sync();
    ring = find("battle_boss_barrage_ring");
    if (repeatedReleases != 0 || !battle.GetBoss()->DidBeginChargeThisStep() ||
        !ring) return false;
    const float dashStartScale = ring->scale;
    const float dashStartOpacity = ring->opacity;
    for (int tick = 0; tick < 8; ++tick) update();
    sync();
    ring = find("battle_boss_barrage_ring");
    if (!ring || ring->scale <= dashStartScale || ring->opacity >= dashStartOpacity)
        return false;
    for (int tick = 0; tick < 25; ++tick) update();
    sync();
    return !find("battle_boss_barrage_ring");
}

bool VerifyBossHierarchy(const BattleCombatConfig& combat) {
    FirstPersonGame player(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession session(BattlePreviewKind::Practice, player, {}, combat);
    GameInput input{};
    input.practiceCommand = PracticeCommand::BossSpawn;
    session.Update(kStep, input, 0.0f, 0.0f);
    if (!session.GetBoss()) return false;
    BattleAssetCatalog assets;
    ModelInstance prototype;
    prototype.initialXDegrees = 0.0f;
    prototype.initialYDegrees = 0.0f;
    prototype.initialZDegrees = 0.0f;
    prototype.rotationXDegreesPerSecond = 0.0f;
    prototype.rotationYDegreesPerSecond = 0.0f;
    for (const char* key : {"boss_core", "boss_cone_left",
            "boss_cone_right", "boss_cone_lower",
            "boss_crystal_spike", "boss_crystal_cube"}) {
        assets.Add(key, prototype);
    }
    FirstPersonScenePresenter presenter(ModelScene{});
    const auto worldOf = [&](std::string_view id, Matrix4x4& world) {
        const ModelInstance* model = FindModelById(presenter.GetScene(), id);
        return model && TryBuildModelWorldTransform(
            presenter.GetScene(), *model, world);
    };
    const auto sameOrigin = [](const Matrix4x4& actual,
            const Matrix4x4& expected) {
        return std::abs(actual.elements[3][0] -
                expected.elements[3][0]) < 0.002f &&
            std::abs(actual.elements[3][1] -
                expected.elements[3][1]) < 0.002f &&
            std::abs(actual.elements[3][2] -
                expected.elements[3][2]) < 0.002f;
    };
    const auto checkPose = [&] {
        presenter.SyncBattle(session, assets);
        const BattleBoss& boss = *session.GetBoss();
        const BossVisualPose pose = boss.GetVisualPose();
        const Vector3& position = boss.GetPosition();
        const Matrix4x4 root = MultiplyMatrices(
            MultiplyMatrices(MultiplyMatrices(
                MakeRotationZMatrix(pose.rootRotation.z),
                MakeRotationXMatrix(pose.rootRotation.x)),
                MakeRotationYMatrix(pose.rootRotation.y)),
            MakeTranslationMatrix(position.x, position.y, position.z));
        Matrix4x4 core{};
        Matrix4x4 cone{};
        Matrix4x4 spike{};
        Matrix4x4 cube{};
        if (!worldOf("battle_boss_core", core) ||
            !worldOf("battle_boss_left_cone", cone) ||
            !worldOf("battle_boss_spike_slot_0", spike) ||
            !worldOf("battle_boss_cube_slot_0", cube)) {
            return false;
        }
        const BossPartPose& left = pose.cones[0];
        const Matrix4x4 partRotation = MultiplyMatrices(
            MultiplyMatrices(MakeRotationZMatrix(left.rotation.z),
                MakeRotationXMatrix(left.rotation.x)),
            MakeRotationYMatrix(left.rotation.y));
        const Matrix4x4 expectedCone = MultiplyMatrices(
            MultiplyMatrices(MakeTranslationMatrix(left.translation.x,
                left.translation.y, left.translation.z), partRotation),
            MultiplyMatrices(MakeTranslationMatrix(left.rootTranslation.x,
                left.rootTranslation.y, left.rootTranslation.z), root));
        const Matrix4x4 expectedSpike = MultiplyMatrices(
            MakeTranslationMatrix(pose.spikes[0].translation.x,
                pose.spikes[0].translation.y,
                pose.spikes[0].translation.z), root);
        const Matrix4x4 expectedCube = MultiplyMatrices(
            MakeTranslationMatrix(pose.cubes[0].translation.x,
                pose.cubes[0].translation.y,
                pose.cubes[0].translation.z), root);
        return sameOrigin(core, root) &&
            sameOrigin(cone, expectedCone) &&
            sameOrigin(spike, expectedSpike) &&
            sameOrigin(cube, expectedCube);
    };
    if (!checkPose()) return false;
    for (int step = 0; step < 120; ++step)
        session.Update(kStep, {}, 0.0f, 0.0f);
    input.practiceCommand = PracticeCommand::BossCycleNeedles;
    session.Update(kStep, input, 0.0f, 0.0f);
    for (int step = 0; step < 30; ++step)
        session.Update(kStep, {}, 0.0f, 0.0f);
    return session.GetBoss() && checkPose();
}

ReplayResult Play(BattlePreviewKind kind, int renderFps,
    const EncounterConfig& encounter, const BattleCombatConfig& combat) {
    FirstPersonGame player(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    BattleCombatConfig replayCombat = combat;
    // The scripted controller does not intercept crystals; Base damage and
    // GameOver are verified separately from this input-driven clear replay.
    if (kind == BattlePreviewKind::Boss)
        replayCombat.enemy.generatorHitPoints = 20;
    CombatSession session(kind, player, encounter, replayCombat);
    FixedStepClock clock;
    GameInput start{};
    start.battleStart.pressed = true;
    session.Update(kStep, start, 0.0f, 0.0f);
    int attacks = 0;
    int steps = 0;
    bool sawBattleModel = false;
    bool sawReadyUltimateModel = false;
    bool sawFlyingUltimateFlame = false;
    BattleAssetCatalog assets;
    for (const char* key : {"missile_unit", "bomber", "charge_unit",
            "missile", "floating_bomb", "boss_core", "boss_cone_left",
            "boss_cone_right", "boss_cone_lower", "boss_crystal_spike",
            "boss_crystal_cube", "flame", "ultimate_fist"}) {
        assets.Add(key, ModelInstance{});
    }
    FirstPersonScenePresenter presenter(ModelScene{});
    std::string selectedId;
    bool dodgeDown = false;
    int boxerWindupSteps = -1;
    for (int frame = 0; frame < renderFps * 240 &&
            session.GetPhase() != BattlePhase::Clear &&
            session.GetPhase() != BattlePhase::GameOver; ++frame) {
        const int count = clock.Advance(1.0 / renderFps);
        for (int index = 0; index < count &&
                session.GetPhase() != BattlePhase::Clear &&
                session.GetPhase() != BattlePhase::GameOver; ++index) {
            GameInput input{};
            if (boxerWindupSteps >= 0) ++boxerWindupSteps;
            if (kind == BattlePreviewKind::Day2 ||
                kind == BattlePreviewKind::Boss) {
                input.moveX = ((steps / 120) % 2 == 0) ? 1.0f : -1.0f;
                bool chargeThreat = false;
                for (const BattleEnemy& enemy : session.GetEnemies()) {
                    if (!enemy.defeated && enemy.type ==
                            BattleEnemyType::ChargeUnit &&
                        enemy.chargeState == BattleEnemy::ChargeState::Charging) {
                        const Vector3& playerPosition =
                            player.GetPlayer().GetPosition();
                        chargeThreat |= std::hypot(enemy.position.x -
                            playerPosition.x, enemy.position.z -
                            playerPosition.z) < 14.0f;
                    }
                }
                if (kind == BattlePreviewKind::Boss && session.GetBoss()) {
                    const BattleBoss& boss = *session.GetBoss();
                    const Vector3& playerPosition =
                        player.GetPlayer().GetPosition();
                    if (boss.GetMode() == BossMode::Boxer ||
                        boss.GetMode() == BossMode::NeedleCombo) {
                        input.moveY = -1.0f;
                    }
                    chargeThreat |= (boss.GetMode() == BossMode::Charge ||
                        boss.GetMode() == BossMode::NeedleCombo) &&
                        std::hypot(boss.GetPosition().x - playerPosition.x,
                            boss.GetPosition().z - playerPosition.z) < 12.0f;
                    chargeThreat |= boss.GetMode() == BossMode::Boxer &&
                        boxerWindupSteps == 12;
                }
                const bool canDodge = player.GetPlayer().GetDodgeState() ==
                    PlayerDodgeState::Ready;
                input.dodge.down = chargeThreat && canDodge;
                input.dodge.pressed = input.dodge.down && !dodgeDown;
                dodgeDown = input.dodge.down;
            }
            Vector3 target{};
            bool hasTarget = false;
            if (kind == BattlePreviewKind::Boss && session.GetBoss()) {
                target = session.GetBoss()->GetPosition();
                hasTarget = true;
            } else {
                for (const BattleEnemy& enemy : session.GetEnemies()) {
                    if (!enemy.defeated && enemy.deployed &&
                        enemy.id == selectedId) {
                        target = enemy.position;
                        hasTarget = true;
                        break;
                    }
                }
                if (!hasTarget) {
                    selectedId.clear();
                    for (const BattleEnemyType type : {
                            BattleEnemyType::MissileUnit,
                            BattleEnemyType::Bomber,
                            BattleEnemyType::ChargeUnit}) {
                        for (const BattleEnemy& enemy : session.GetEnemies()) {
                            if (!enemy.defeated && enemy.deployed &&
                                enemy.type == type) {
                                target = enemy.position;
                                hasTarget = true;
                                selectedId = enemy.id;
                                break;
                            }
                        }
                        if (hasTarget) {
                            break;
                        }
                    }
                }
            }
            float mouseX = 0.0f;
            if (hasTarget) {
                const Vector3 origin = player.GetPlayer().GetPosition();
                float yaw = std::atan2(target.x - origin.x,
                    target.z - origin.z);
                if (kind != BattlePreviewKind::Boss) {
                    const float distance = std::hypot(target.x - origin.x,
                        target.z - origin.z);
                    const PunchArmState left = player.GetLeftArm().GetState();
                    const bool useLeft = left == PunchArmState::Ready ||
                        left == PunchArmState::Charging ||
                        left == PunchArmState::Charged;
                    yaw += (useLeft ? 1.0f : -1.0f) *
                        std::atan2(FirstPersonTuning::kShoulderHalfWidth,
                            std::max(1.0f, distance - 4.0f));
                }
                const float error = std::remainder(yaw - player.GetCamera().GetYaw(),
                    6.283185307f);
                mouseX = std::clamp(error /
                    FirstPersonTuning::kMouseLookSensitivity, -75.0f, 75.0f);
                const float bodyError = std::abs(std::remainder(yaw -
                    player.GetPlayer().GetBodyYaw(), 6.283185307f));
                if (kind == BattlePreviewKind::Boss) {
                    if (bodyError < 0.045f &&
                        player.GetUltimateState() == UltimateState::Idle) {
                        input.leftMouseDown = true;
                        input.rightMouseDown = true;
                    }
                    if (player.GetUltimateState() == UltimateState::Forming ||
                        player.GetUltimateState() == UltimateState::Ready) {
                        input.leftMouseDown = true;
                        input.rightMouseDown = true;
                    }
                    if (player.GetUltimateState() == UltimateState::Ready) {
                        input.leftMouseDown = false;
                        input.rightMouseDown = false;
                        ++attacks;
                    }
                } else if (bodyError < 0.055f) {
                    const PunchArmState left = player.GetLeftArm().GetState();
                    const PunchArmState right = player.GetRightArm().GetState();
                    if (left == PunchArmState::Charging ||
                        left == PunchArmState::Ready) {
                        input.leftMouseDown = true;
                    } else if (left == PunchArmState::Charged) {
                        ++attacks;
                    }
                    if (left != PunchArmState::Ready &&
                        left != PunchArmState::Charging &&
                        left != PunchArmState::Charged) {
                        if (right == PunchArmState::Charging ||
                            right == PunchArmState::Ready) {
                            input.rightMouseDown = true;
                        } else if (right == PunchArmState::Charged) {
                            ++attacks;
                        }
                    }
                }
            }
            session.Update(kStep, input, mouseX, 0.0f);
            ++steps;
            if (kind == BattlePreviewKind::Boss && session.GetBoss() &&
                session.GetBoss()->DidBeginStrikeThisStep()) {
                boxerWindupSteps = 0;
            }
        if (kind == BattlePreviewKind::Boss &&
            ((player.GetUltimateState() == UltimateState::Ready &&
                    !sawReadyUltimateModel) ||
                (player.GetUltimateState() == UltimateState::Flying &&
                    !sawFlyingUltimateFlame))) {
            presenter.SyncBattle(session, assets);
            const auto hasModel = [&](const char* id) {
                return std::any_of(presenter.GetScene().models.begin(),
                    presenter.GetScene().models.end(),
                    [&](const ModelInstance& model) { return model.id == id; });
            };
            sawReadyUltimateModel |= player.GetUltimateState() ==
                UltimateState::Ready && hasModel("battle_ultimate");
            sawFlyingUltimateFlame |= player.GetUltimateState() ==
                UltimateState::Flying && hasModel("battle_ultimate_flame");
        }
        if (steps % 120 == 0 && !sawBattleModel) {
            presenter.SyncBattle(session, assets);
            sawBattleModel = std::any_of(presenter.GetScene().models.begin(),
                presenter.GetScene().models.end(), [](const ModelInstance& model) {
                    return model.id.starts_with("battle_");
                });
        }
        }
    }
    presenter.SyncBattle(session, assets);
    const bool hasEndBattleModel = std::any_of(
        presenter.GetScene().models.begin(),
        presenter.GetScene().models.end(), [](const ModelInstance& model) {
            return model.id.starts_with("battle_");
        });
    const bool hasEndHalo = std::any_of(
        presenter.GetScene().models.begin(),
        presenter.GetScene().models.end(), [](const ModelInstance& model) {
            return model.id.starts_with("battle_boss_spike_slot_") ||
                model.id.starts_with("battle_boss_cube_slot_");
        });
    const bool hasEndBossBody = FindModelById(
        presenter.GetScene(), "battle_boss_core") != nullptr ||
        FindModelById(presenter.GetScene(), "battle_boss_left_cone") != nullptr;
    if (!sawBattleModel || (session.GetPhase() == BattlePhase::Clear &&
            (kind == BattlePreviewKind::Boss
                ? hasEndBossBody || hasEndHalo : hasEndBattleModel)) ||
        (kind == BattlePreviewKind::Boss &&
            (!sawReadyUltimateModel || !sawFlyingUltimateFlame))) {
        std::printf("FAIL: battle scene state saw=%d end=%d halo=%d ready=%d flame=%d kind=%d phase=%d\n",
            sawBattleModel, hasEndBattleModel, hasEndHalo,
            sawReadyUltimateModel, sawFlyingUltimateFlame,
            static_cast<int>(kind), static_cast<int>(session.GetPhase()));
        return {};
    }
    ReplayResult result;
    result.phase = session.GetPhase();
    result.wave = session.GetWaveIndex();
    result.bossHitPoints = session.GetBoss()
        ? session.GetBoss()->GetHitPoints() : 0;
    result.baseHitPoints = session.GetBaseHitPoints();
    result.playerHitPoints = player.GetVitality().GetHitPoints();
    result.steps = steps;
    result.attacksLaunched = attacks;
    std::printf("kind=%d fps=%d phase=%d wave=%d boss=%d base=%d player=%d steps=%d attacks=%d\n",
        static_cast<int>(kind), renderFps, static_cast<int>(result.phase),
        result.wave, result.bossHitPoints, result.baseHitPoints,
        result.playerHitPoints, steps, attacks);
    return result;
}

bool VerifyUltimateFormationPose() {
    FirstPersonGame player(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession session(BattlePreviewKind::Practice, player);
    ModelScene scene;
    for (const char* id : {"left_fist", "right_fist",
            "left_upper_arm", "right_upper_arm"}) {
        ModelInstance model;
        model.id = id;
        scene.models.push_back(model);
    }
    FirstPersonScenePresenter presenter(std::move(scene));
    GameInput charge{};
    charge.leftMouseDown = true;
    charge.rightMouseDown = true;
    float initialArmSeparation = -1.0f;
    float middleArmSeparation = -1.0f;
    float finalArmSeparation = -1.0f;
    float middleFistSeparation = -1.0f;
    float finalFistSeparation = -1.0f;
    for (int tick = 0; tick < 400; ++tick) {
        session.Update(kStep, charge, 0.0f, 0.0f);
        if (player.GetUltimateState() != UltimateState::Forming)
            continue;
        const float ratio = player.GetUltimateFormationRatio();
        presenter.Sync(player);
        const ModelScene& pose = presenter.GetScene();
        const ModelInstance* leftArm = FindModelById(pose, "left_upper_arm");
        const ModelInstance* rightArm = FindModelById(pose, "right_upper_arm");
        const ModelInstance* leftFist = FindModelById(pose, "left_fist");
        const ModelInstance* rightFist = FindModelById(pose, "right_fist");
        if (!leftArm || !rightArm || !leftFist || !rightFist)
            return false;
        const float armSeparation = rightArm->position.x -
            leftArm->position.x;
        const float fistSeparation = rightFist->position.x -
            leftFist->position.x;
        if (ratio == 0.0f && initialArmSeparation < 0.0f)
            initialArmSeparation = armSeparation;
        if (ratio >= 0.45f && ratio < 0.55f) {
            middleArmSeparation = armSeparation;
            middleFistSeparation = fistSeparation;
        }
        if (ratio >= 0.95f) {
            finalArmSeparation = armSeparation;
            finalFistSeparation = fistSeparation;
            break;
        }
    }
    if (!(initialArmSeparation > middleArmSeparation &&
            middleArmSeparation > finalArmSeparation &&
            middleFistSeparation > finalFistSeparation))
        return false;
    GameInput cancel{};
    session.Update(kStep, cancel, 0.0f, 0.0f);
    presenter.Sync(player);
    return player.GetUltimateState() == UltimateState::Idle &&
        player.GetUltimateFormationRatio() == 0.0f;
}
}

int main(int argc, char** argv) {
    if (argc != 2) {
        return 1;
    }
    const std::filesystem::path configDirectory = argv[1];
    EncounterConfig day1;
    EncounterConfig day2;
    BattleCombatConfig combat;
    std::string error;
    if (!LoadEncounterConfig(configDirectory / "day1-encounter.cfg", day1,
            error) || !LoadEncounterConfig(configDirectory /
            "day2-encounter.cfg", day2, error) ||
        !LoadBattleCombatConfig(configDirectory, combat, error)) {
        std::printf("FAIL: %s\n", error.c_str());
        return 1;
    }
    if (!VerifyBossHierarchy(combat)) {
        std::puts("FAIL: Boss core, cone or crystal parent transform differed from the original hierarchy");
        return 1;
    }
    if (!VerifyBossWindupEffects(combat)) {
        std::puts("FAIL: Boss needle tint, Swarmfall ring or attack cues");
        return 1;
    }
    if (!VerifyDefensePresentationReset(combat)) {
        std::puts("FAIL: destroyed defense visuals leaked into the next Tutorial or reset");
        return 1;
    }
    if (!VerifyChargeFlameStopsOnDefeat(combat)) {
        std::puts("FAIL: ChargeUnit flame did not stop on defeat or return after reset");
        return 1;
    }
    if (!VerifyTutorialIntroPresentation()) {
        std::puts("FAIL: tutorial briefing camera, generator or shield presentation");
        return 1;
    }
    if (!VerifySkippedTutorialHandoff(configDirectory)) {
        std::puts("FAIL: skipping the tutorial did not restore the generator or driving view");
        return 1;
    }
    if (!VerifyUltimateFormationPose()) {
        std::puts("FAIL: Ultimate fists and upper arms did not converge together");
        return 1;
    }
    if (!VerifyCockpitMount()) {
        std::puts("FAIL: startup cockpit mount and rendered eye position differ");
        return 1;
    }
    if (!VerifyTutorialProjectileModel()) {
        std::puts("FAIL: training projectile must use the scaled Target and align its flame");
        return 1;
    }
    if (!VerifyTutorialVisualEffects()) {
        std::puts("FAIL: tutorial shield and explosion effects were not rendered");
        return 1;
    }
    if (!VerifyCrystalPresentation(combat)) {
        std::puts("FAIL: Boss Spike/Cube tint or transparency differed from the original");
        return 1;
    }
    if (!VerifyPracticeBossFinalEffect(combat)) {
        std::puts("FAIL: practice Boss final explosion or model removal");
        return 1;
    }
    if (!VerifyEnemyInterpolation(combat)) {
        std::puts("FAIL: enemy or missile facing interpolation at 0/0.5/1");
        return 1;
    }
    for (const auto [kind, encounter] : {
            std::pair{BattlePreviewKind::Day1, day1},
            std::pair{BattlePreviewKind::Day2, day2},
            std::pair{BattlePreviewKind::Boss, EncounterConfig{}}}) {
        for (const int renderFps : {30, 60, 120}) {
            const ReplayResult result = Play(kind, renderFps, encounter, combat);
            if (result.phase != BattlePhase::Clear ||
                result.attacksLaunched == 0 ||
                ((kind == BattlePreviewKind::Day1 ||
                    kind == BattlePreviewKind::Day2) && result.wave !=
                    static_cast<int>((kind == BattlePreviewKind::Day1
                        ? day1.waves.size() : day2.waves.size()) - 1)) ||
                (kind == BattlePreviewKind::Boss &&
                    result.bossHitPoints != 0)) {
                std::puts("FAIL: input-driven battle did not reach Clear");
                return 1;
            }
        }
    }
    FirstPersonGame retryPlayer(GameConfig{}, {20.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    BattleCombatConfig retryConfig = combat;
    retryConfig.enemy.generatorHitPoints = 1;
    CombatSession retrySession(BattlePreviewKind::MissileUnit,
        retryPlayer, {}, retryConfig);
    GameInput enter{};
    enter.battleStart.pressed = true;
    retrySession.Update(kStep, enter, 0.0f, 0.0f);
    int landingCues = 0;
    for (int step = 0; step < 3000 &&
            retrySession.GetPhase() != BattlePhase::GameOver; ++step) {
        retrySession.Update(kStep, {}, 0.0f, 0.0f);
        const auto& cues = retrySession.GetFeedbackEvents();
        const int inStep = static_cast<int>(std::count(cues.begin(),
            cues.end(), BattleFeedbackEvent::EnemyLanded));
        if (inStep > 1) {
            std::puts("FAIL: enemy landing cue repeated in one step");
            return 1;
        }
        landingCues += inStep;
    }
    if (retrySession.GetPhase() != BattlePhase::GameOver ||
        retrySession.GetGeneratorHitPoints() != 0 ||
        retrySession.GetBaseHitPoints() != 0 ||
        retryPlayer.GetVitality().IsDefeated() ||
        landingCues != 1) {
        std::puts("FAIL: unattended battle did not reach GameOver");
        return 1;
    }
    GameInput reset{};
    reset.resetTarget.pressed = true;
    retrySession.Update(kStep, reset, 0.0f, 0.0f);
    if (retrySession.GetPhase() != BattlePhase::Ready ||
        retrySession.GetDefenseState() != DefenseState::ShieldActive ||
        retrySession.GetGeneratorHitPoints() != 1 ||
        retrySession.GetBaseHitPoints() != 1 ||
        !retrySession.GetEnemies().empty()) {
        std::puts("FAIL: R did not reset the battle after GameOver");
        return 1;
    }
    retrySession.Update(kStep, enter, 0.0f, 0.0f);
    for (int step = 0; step < 181; ++step) {
        retrySession.Update(kStep, {}, 0.0f, 0.0f);
    }
    if (retrySession.GetPhase() != BattlePhase::Playing ||
        retrySession.GetEnemies().empty()) {
        std::puts("FAIL: Enter did not restart the battle after R");
        return 1;
    }
    std::puts("PASS: input-driven Day1/Day2/Boss Clear at 30/60/120 FPS and GameOver retry");
    return 0;
}
