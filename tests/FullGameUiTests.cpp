#include "Rendering/FullGameUi.h"
#include "Rendering/CombatRadar.h"

#include "Data/GameConfig.h"
#include "Gameplay/Cockpit/CockpitPresentation.h"
#include "Gameplay/Combat/CombatSession.h"
#include "Gameplay/Player/FirstPersonTuning.h"
#include "Gameplay/Tutorial/TutorialSession.h"
#include "Gameplay/Tutorial/TutorialIntroPresentation.h"
#include "Gameplay/Tutorial/TutorialHudReveal.h"
#include "Gameplay/Tutorial/TutorialEncounter.h"
#include "Game/FirstPersonGame.h"
#include "Rendering/UiRenderer.h"
#include "Rendering/UiLayout.h"
#include "World/ModelScene.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <numbers>
#include <optional>
#include <string_view>
#include <utility>

namespace {
bool Check(bool condition, const char* name) {
    if (!condition) std::printf("FAIL: %s\n", name);
    return condition;
}

bool Near(float a, float b) { return std::abs(a - b) < 0.001f; }

std::array<float, 3> ProjectAimPoint(const Matrix4x4& matrix,
    const Vector3& point, int width, int height) {
    const float input[]{point.x, point.y, point.z, 1.0f};
    float clip[4]{};
    for (int column = 0; column < 4; ++column)
        for (int row = 0; row < 4; ++row)
            clip[column] += input[row] * matrix.elements[row][column];
    return {(clip[0] / clip[3] + 1.0f) * width * 0.5f,
        (1.0f - clip[1] / clip[3]) * height * 0.5f, clip[3]};
}

std::optional<std::array<float, 2>> FarAimLineEndpoint(
    const UiDrawList& list, float red, float green) {
    float smallestY = std::numeric_limits<float>::infinity();
    std::optional<std::array<float, 2>> result;
    for (const UiCommand& command : list.GetCommands()) {
        if (command.image != "white1x1.png" ||
            !Near(command.color.r, red) ||
            !Near(command.color.g, green)) continue;
        const float centerX = command.x + command.width * 0.5f;
        const float centerY = command.y + command.height * 0.5f;
        const float halfX = std::cos(command.rotationRadians) *
            command.width * 0.5f;
        const float halfY = std::sin(command.rotationRadians) *
            command.width * 0.5f;
        for (const auto endpoint : {
                std::array{centerX - halfX, centerY - halfY},
                std::array{centerX + halfX, centerY + halfY}}) {
            if (endpoint[1] < smallestY) {
                smallestY = endpoint[1];
                result = endpoint;
            }
        }
    }
    return result;
}

bool HasAimLineEndpoint(const UiDrawList& list, float red, float green,
    const std::array<float, 3>& expected) {
    for (const UiCommand& command : list.GetCommands()) {
        if (command.image != "white1x1.png" ||
            !Near(command.color.r, red) ||
            !Near(command.color.g, green)) continue;
        const float centerX = command.x + command.width * 0.5f;
        const float centerY = command.y + command.height * 0.5f;
        const float halfX = std::cos(command.rotationRadians) *
            command.width * 0.5f;
        const float halfY = std::sin(command.rotationRadians) *
            command.width * 0.5f;
        for (const auto endpoint : {
                std::array{centerX - halfX, centerY - halfY},
                std::array{centerX + halfX, centerY + halfY}})
            if (std::hypot(endpoint[0] - expected[0],
                    endpoint[1] - expected[1]) < 1.0f) return true;
    }
    return false;
}

int CountAimCommands(const UiDrawList& list, float red, float green,
    float blue, float alpha) {
    int count = 0;
    for (const UiCommand& command : list.GetCommands()) {
        if (command.image == "white1x1.png" &&
            Near(command.color.r, red) && Near(command.color.g, green) &&
            Near(command.color.b, blue) && Near(command.color.a, alpha))
            ++count;
    }
    return count;
}

std::vector<std::array<float, 2>> CoverageRingCenters(
    const UiDrawList& list, float red, float green, float alpha) {
    std::vector<std::array<float, 2>> centers;
    std::array<float, 2> sum{};
    int segments = 0;
    for (const UiCommand& command : list.GetCommands()) {
        if (command.image != "white1x1.png" ||
            !Near(command.color.r, red) ||
            !Near(command.color.g, green) ||
            !Near(command.color.a, alpha)) continue;
        sum[0] += command.x + command.width * 0.5f;
        sum[1] += command.y + command.height * 0.5f;
        if (++segments == 16) {
            centers.push_back({sum[0] / 16.0f, sum[1] / 16.0f});
            sum = {};
            segments = 0;
        }
    }
    return centers;
}

float MeanAimX(const UiDrawList& list, float red, float green,
    float blue, float alpha) {
    float sum = 0.0f;
    int count = 0;
    for (const UiCommand& command : list.GetCommands()) {
        if (command.image == "white1x1.png" &&
            Near(command.color.r, red) && Near(command.color.g, green) &&
            Near(command.color.b, blue) && Near(command.color.a, alpha)) {
            sum += command.x + command.width * 0.5f;
            ++count;
        }
    }
    return count > 0 ? sum / count : 0.0f;
}

float CenteredTextX(std::string_view text, float scale = 1.2f) {
    return 640.0f - static_cast<float>(text.size()) * 9.0f * scale * 0.5f;
}

int FindText(const UiDrawList& list, std::string_view text, float x, float y,
    float scale = 1.0f) {
    UiDrawList expected;
    expected.Text(text, x, y, scale);
    const auto& actual = list.GetCommands();
    const auto& wanted = expected.GetCommands();
    if (wanted.empty() || wanted.size() > actual.size()) return -1;
    for (std::size_t start = 0; start + wanted.size() <= actual.size(); ++start) {
        bool matches = true;
        for (std::size_t index = 0; index < wanted.size(); ++index) {
            const UiCommand& a = actual[start + index];
            const UiCommand& b = wanted[index];
            if (a.image != b.image || !Near(a.x, b.x) || !Near(a.y, b.y) ||
                !Near(a.u, b.u) || !Near(a.v, b.v) || !Near(a.width, b.width)) {
                matches = false;
                break;
            }
        }
        if (matches) return static_cast<int>(start);
    }
    return -1;
}

int FindRectangle(const UiDrawList& list, float x, float y, float width,
    float height, float alpha = -1.0f) {
    const auto& commands = list.GetCommands();
    for (std::size_t index = 0; index < commands.size(); ++index) {
        const UiCommand& command = commands[index];
        if (command.image == "white1x1.png" && Near(command.x, x) &&
            Near(command.y, y) && Near(command.width, width) &&
            Near(command.height, height) &&
            (alpha < 0.0f || Near(command.color.a, alpha)))
            return static_cast<int>(index);
    }
    return -1;
}

int FindDiamond(const UiDrawList& list, float centerX, float centerY,
    float size, float alpha) {
    const int index = FindRectangle(list, centerX - size * 0.5f,
        centerY - size * 0.5f, size, size, alpha);
    return index >= 0 && Near(list.GetCommands()[index].rotationRadians,
        0.7853982f) ? index : -1;
}

int FindRadarRay(const UiDrawList& list, UiColor color) {
    const auto& commands = list.GetCommands();
    for (std::size_t index = 0; index < commands.size(); ++index) {
        const UiCommand& command = commands[index];
        if (command.image == "white1x1.png" &&
            command.width > 0.0f && Near(command.height, 1.5f) &&
            Near(command.color.r, color.r) &&
            Near(command.color.g, color.g) &&
            Near(command.color.b, color.b) &&
            Near(command.color.a, color.a))
            return static_cast<int>(index);
    }
    return -1;
}

bool RadarRayCovers(const UiDrawList& list, UiColor color,
    const RadarPoint& point) {
    if (!point.visible) return false;
    for (const UiCommand& command : list.GetCommands()) {
        if (command.image != "white1x1.png" ||
            !Near(command.height, 1.5f) ||
            !Near(command.color.r, color.r) ||
            !Near(command.color.g, color.g) ||
            !Near(command.color.b, color.b) ||
            !Near(command.color.a, color.a)) continue;
        const float centerX = command.x + command.width * 0.5f;
        const float centerY = command.y + command.height * 0.5f;
        const float offsetX = point.x - centerX;
        const float offsetY = point.y - centerY;
        const float along = offsetX * std::cos(command.rotationRadians) +
            offsetY * std::sin(command.rotationRadians);
        const float across = -offsetX * std::sin(command.rotationRadians) +
            offsetY * std::cos(command.rotationRadians);
        if (std::abs(along) <= command.width * 0.5f + 0.15f &&
            std::abs(across) <= 0.85f) return true;
    }
    return false;
}

bool HasAimOutline(const UiDrawList& list, const RadarPoint& point,
    float size, UiColor color) {
    const int top = FindRectangle(list, point.x - size * 0.5f,
        point.y - size * 0.5f, size, 1.0f, color.a);
    if (top < 0) return false;
    const UiColor actual = list.GetCommands()[top].color;
    return Near(actual.r, color.r) && Near(actual.g, color.g) &&
        Near(actual.b, color.b);
}

int CountRingSegments(const UiDrawList& list, float centerX,
    float centerY, float radius, UiPlacement placement) {
    int count = 0;
    for (const UiCommand& command : list.GetCommands()) {
        if (command.image != "white1x1.png" ||
            command.placement != placement ||
            !Near(command.height, 1.0f) ||
            !Near(command.color.a, 0.25f)) continue;
        const float distance = std::hypot(
            command.x + command.width * 0.5f - centerX,
            command.y + command.height * 0.5f - centerY);
        if (std::abs(distance - radius) < 0.01f) ++count;
    }
    return count;
}

bool HasRightRadar(const UiDrawList& list) {
    return CountRingSegments(list, 1165.0f, 540.0f,
        75.0f, UiPlacement::RightEdge) == 48;
}

bool DefenseCellIs(const UiDrawList& list, int index, UiColor color) {
    const int command = FindRectangle(list, 499.0f + index * 19.0f,
        68.0f, 16.0f, 10.0f);
    if (command < 0) return false;
    const UiColor actual = list.GetCommands()[command].color;
    return Near(actual.r, color.r) && Near(actual.g, color.g) &&
        Near(actual.b, color.b) && Near(actual.a, color.a);
}

int CountLockBars(const UiDrawList& list, float red) {
    int count = 0;
    for (const UiCommand& command : list.GetCommands()) {
        if (command.image == "white1x1.png" && Near(command.width, 64.0f) &&
            Near(command.height, 3.0f) && Near(command.color.r, red))
            ++count;
    }
    return count;
}

void WaitTutorial(TutorialSession& tutorial, TutorialObservation& observation) {
    for (int tick = 0; tick < 80; ++tick)
        tutorial.Update(1.0f / 60.0f, {}, observation);
}

bool ShowsGameOver(const UiDrawList& list) {
    return FindText(list, "MISSION FAILED", 485, 270, 2.5f) >= 0 &&
        FindText(list, "ENTER / START TO RETRY", 475, 326, 1.25f) >= 0 &&
        FindText(list, "SYSTEM OFFLINE", 500, 280, 2.0f) < 0 &&
        FindText(list, "REBOOTING...", 525, 230, 1.6f) < 0 &&
        FindRectangle(list, 0, 0, 1280, 720) < 0;
}

bool VerifyNeedleGameOver(int startingHp, bool lethalFollowup) {
    constexpr float step = 1.0f / 60.0f;
    BattleCombatConfig config;
    config.boss.idleDecisionInterval = 100.0f;
    config.boss.crystalSpikeInitialDelay = 100.0f;
    config.boss.crystalCubeInitialDelay = 100.0f;
    PlayerCombatConfig playerConfig;
    playerConfig.maximumHitPoints = startingHp;
    FirstPersonGame player(GameConfig{}, {0.0f, 5.85f, 18.0f},
        std::vector<FirstPersonTarget>{}, playerConfig);
    CombatSession battle(BattlePreviewKind::Boss, player, {}, config);
    battle.Start(true);
    for (int tick = 0; tick < 600 &&
            battle.GetBoss()->GetMode() == BossMode::Entrance; ++tick)
        battle.Update(step, {}, 0.0f, 0.0f);
    GameInput needle{};
    needle.practiceCommand = PracticeCommand::BossNeedleCombo;
    battle.Update(step, needle, 0.0f, 0.0f, true);

    bool finisherHit = false;
    for (int tick = 0; tick < 240 && !finisherHit &&
            battle.GetPhase() == BattlePhase::Playing; ++tick) {
        GameInput move{};
        if (player.GetPlayer().GetImpactState() != PlayerImpactState::NeedleStun)
            move.moveX = 1.0f;
        battle.Update(step, move, 0.0f, 0.0f);
        finisherHit = std::any_of(player.GetEvents().playerHits.begin(),
            player.GetEvents().playerHits.end(), [](const PlayerHitFeedback& hit) {
                return hit.type == PlayerHitType::NeedleFinisher;
            });
    }
    if (!finisherHit || player.GetVitality().GetHitPoints() != startingHp - 1)
        return false;

    FlowScreenState flow{};
    flow.phase = FlowPhase::Boss;
    flow.presentation = FlowPresentation::Normal;
    CockpitPresentation cockpit;
    UiDrawList list;
    ModelScene scene;
    const auto draw = [&] {
        BuildFullGameUi(flow, nullptr, &battle, player, 0.0, cockpit,
            false, scene, list);
    };
    if (startingHp == 1) {
        draw();
        return battle.GetPhase() == BattlePhase::GameOver &&
            !player.IsSystemOffline() && ShowsGameOver(list);
    }
    for (int tick = 0; tick < 95; ++tick) {
        battle.Update(step, {}, 0.0f, 0.0f);
        cockpit.SetEmergency(player.IsSystemOffline(), player.GetOfflineRemaining());
    }
    draw();
    if (!player.IsSystemOffline() ||
        FindText(list, "SYSTEM OFFLINE", 500, 280, 2.0f) < 0) return false;

    if (lethalFollowup) {
        player.ReceivePlayerHit(PlayerHitType::Projectile);
        battle.Update(step, {}, 0.0f, 0.0f);
        // Even a stale emergency presentation must yield to the battle result.
        draw();
        if (!player.IsSystemOffline() || battle.GetPhase() != BattlePhase::GameOver ||
            !ShowsGameOver(list)) return false;
        for (int tick = 0; tick < 240; ++tick)
            battle.Update(step, {}, 0.0f, 0.0f);
        draw();
        if (!ShowsGameOver(list)) return false;
        GameInput retry{};
        retry.battleStart.pressed = true;
        battle.Update(step, retry, 0.0f, 0.0f);
        return battle.GetPhase() == BattlePhase::Countdown &&
            !player.IsSystemOffline() &&
            player.GetVitality().GetHitPoints() == startingHp;
    }

    bool showedReboot = false;
    for (int tick = 0; tick < 240 && player.IsSystemOffline(); ++tick) {
        battle.Update(step, {}, 0.0f, 0.0f);
        cockpit.SetEmergency(player.IsSystemOffline(), player.GetOfflineRemaining());
        if (!showedReboot && cockpit.IsAllGreenVisible()) {
            draw();
            showedReboot = FindText(list, "REBOOTING...", 525, 230, 1.6f) >= 0;
        }
    }
    return showedReboot && !player.IsSystemOffline() &&
        battle.GetPhase() == BattlePhase::Playing;
}

bool VerifyOfflineBaseFailure() {
    constexpr float step = 1.0f / 60.0f;
    BattleCombatConfig config;
    config.enemy.generatorHitPoints = 1;
    config.enemy.missileFireCooldown = 0.15f;
    config.projectile.missileSpeed = 30.0f;
    FirstPersonGame player(GameConfig{}, {20.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession battle(BattlePreviewKind::MissileUnit, player, {}, config);
    battle.Start(true);
    for (int tick = 0; tick < 900 && battle.IsDefenseBarrierActive() &&
            battle.GetGeneratorHitPoints() > 0; ++tick)
        battle.Update(step, {}, 0.0f, 0.0f);
    if (battle.GetDefenseState() != DefenseState::ShieldFading) return false;
    player.ReceivePlayerHit(PlayerHitType::NeedleFinisher);
    CockpitPresentation cockpit;
    for (int tick = 0; tick < 240 && battle.GetPhase() == BattlePhase::Playing; ++tick) {
        battle.Update(step, {}, 0.0f, 0.0f);
        cockpit.SetEmergency(player.IsSystemOffline(), player.GetOfflineRemaining());
    }
    FlowScreenState flow{};
    flow.phase = FlowPhase::Day1;
    flow.presentation = FlowPresentation::Normal;
    UiDrawList list;
    BuildFullGameUi(flow, nullptr, &battle, player, 0.0, cockpit,
        false, ModelScene{}, list);
    return battle.GetBaseHitPoints() == 0 && player.IsSystemOffline() &&
        !player.GetVitality().IsDefeated() && battle.GetPhase() == BattlePhase::GameOver &&
        ShowsGameOver(list);
}

bool VerifyBossAttackTransmission() {
    constexpr float step = 1.0f / 60.0f;
    FirstPersonGame player(GameConfig{}, {0.0f, 5.85f, 5.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession battle(BattlePreviewKind::Practice, player);
    const auto update = [&](PracticeCommand command = PracticeCommand::None) {
        GameInput input{};
        input.practiceCommand = command;
        battle.Update(step, input, 0.0f, 0.0f);
    };
    FlowScreenState flow{};
    flow.phase = FlowPhase::Tutorial;
    flow.presentation = FlowPresentation::Normal;
    const ModelScene scene;
    const CockpitPresentation cockpit;
    UiDrawList list;
    const auto draw = [&] {
        BuildFullGameUi(flow, nullptr, &battle, player, 0.0, cockpit,
            false, scene, list);
    };
    update(PracticeCommand::BossSpawn);
    for (int tick = 0; tick < 600 &&
            battle.GetBoss()->GetMode() == BossMode::Entrance; ++tick) update();
    update(PracticeCommand::BossNeedleCombo);
    draw();
    const int sender = FindText(list, "UNKNOWN", 954, 64);
    const int needle = FindText(list, "ShatterSting", 954, 95);
    if (sender < 0 || needle <= sender ||
        list.GetCommands()[needle].placement != UiPlacement::RightEdge ||
        FindText(list, "ShatterSting", 954, 64) >= 0 ||
        FindText(list, "ARSENAL CHIEF", 954, 64) >= 0 ||
        FindText(list, "CONNECTED", 1140, 65, 0.8f) >= 0) return false;
    update(PracticeCommand::BossFullBarrage);
    draw();
    if (FindText(list, "Swarmfall", 954, 95) >= 0 ||
        FindText(list, "ShatterSting", 954, 95) < 0) return false;
    for (int tick = 0; tick < 250 && !battle.GetBoss()->GetSpecialReleaseElapsed(); ++tick)
        update();
    draw();
    if (FindText(list, "Swarmfall", 954, 95) < 0 ||
        FindText(list, "ShatterSting", 954, 95) >= 0) return false;
    for (int tick = 0; tick < 221; ++tick) update();
    draw();
    const int full = FindText(list, "Swarmfall", 954, 95);
    if (full < 0 || list.GetCommands()[full].color.a < 0.99f) return false;
    for (int tick = 0; tick < 10; ++tick) update();
    draw();
    const int fading = FindText(list, "Swarmfall", 954, 95);
    if (fading < 0 ||
        !Near(list.GetCommands()[fading].color.a, 0.5f)) return false;
    for (int tick = 0; tick < 9; ++tick) update();
    draw();
    if (FindText(list, "Swarmfall", 954, 95) >= 0 ||
        FindText(list, "UNKNOWN", 954, 64) >= 0) return false;

    update(PracticeCommand::BossNeedleCombo);
    update(PracticeCommand::BossBoxer);
    draw();
    if (battle.GetBoss()->GetMode() != BossMode::Boxer ||
        FindText(list, "ShatterSting", 954, 95) < 0) return false;
    player.TriggerPracticeOffline();
    update();
    if (battle.GetBossAttackTransmission()) return false;

    battle.Reset();
    player.ResetCombatState();
    update(PracticeCommand::BossSpawn);
    for (int tick = 0; tick < 600 &&
            battle.GetBoss()->GetMode() == BossMode::Entrance; ++tick) update();
    update(PracticeCommand::BossNeedleCombo);
    if (!battle.GetBossAttackTransmission()) return false;
    const Vector3 core = battle.GetBoss()->GetPosition();
    if (!battle.ApplyTargetDamage("target_boss_core", 1,
            BattleAttackImpact{BattleAttackType::Ultimate, core,
                {core.x, core.y, core.z + 1.0f}})) return false;
    update();
    if (!battle.GetBoss()->IsUltimateKnockedDown() ||
        battle.GetBossAttackTransmission()) return false;
    battle.Reset();
    return !battle.GetBossAttackTransmission();
}
}

int main() {
    bool pass = true;
    pass &= Check(VerifyNeedleGameOver(1, false),
        "Fatal Needle finisher shows Game Over before shutdown");
    pass &= Check(VerifyNeedleGameOver(2, true),
        "Lethal hit during Needle shutdown shows Game Over and allows retry");
    pass &= Check(VerifyNeedleGameOver(2, false),
        "Surviving a Needle finisher still shows shutdown and completes reboot");
    pass &= Check(VerifyOfflineBaseFailure(),
        "Base destroyed during shutdown shows Game Over");
    pass &= Check(VerifyBossAttackTransmission(),
        "Boss radio uses its trigger, sender and message rows, lifetime and interruption rules");
    pass &= Check(NextAimGuideMode(AimGuideMode::CrossAndCoverage) ==
            AimGuideMode::PunchTrajectory &&
        NextAimGuideMode(AimGuideMode::PunchTrajectory) ==
            AimGuideMode::RocketCoverage &&
        NextAimGuideMode(AimGuideMode::RocketCoverage) ==
            AimGuideMode::Legacy &&
        NextAimGuideMode(AimGuideMode::Legacy) ==
            AimGuideMode::CrossAndCoverage,
        "Aim guide cycles through cross coverage, line, coverage and classic modes");
    FirstPersonGame aimPlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    ModelScene aimScene;
    aimScene.cameraPosition = {0.0f, 5.85f, -3.0f};
    aimScene.cameraTarget = {0.0f, 5.85f, 1.0f};
    aimScene.interpolationAlpha = 1.0f;
    aimScene.models.clear();
    UiDrawList aimList;
    DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
        AimGuideMode::PunchTrajectory);
    pass &= Check(aimList.GetCommands().empty(),
        "An idle arm has no trajectory or fixed crosshair in the new mode");
    DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
        AimGuideMode::CrossAndCoverage);
    pass &= Check(aimList.GetCommands().size() == 2 &&
        FindRectangle(aimList, 638.5f, 351.0f, 3, 18) >= 0,
        "Cross and coverage keeps the center reticle while both arms are idle");
    aimList.Clear();
    GameInput aimPunchInput{};
    aimPunchInput.leftPunchKeyDown = true;
    aimPunchInput.rightPunchKeyDown = true;
    aimPlayer.Update(1.0 / 60.0, aimPunchInput, 0.0f, 0.0f);
    DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
        AimGuideMode::PunchTrajectory);
    pass &= Check(CountAimCommands(aimList, 0.20f, 0.85f, 1.0f, 0.55f) == 48 &&
        CountAimCommands(aimList, 1.0f, 0.55f, 0.12f, 0.55f) == 48,
        "Both charging Punch fists draw independent hitbox circles");
    const auto punchReach = aimPlayer.GetLeftArm().GetPunchReachHitbox(
        aimPlayer.GetPlayer().GetPosition(), aimPlayer.GetPlayer().GetBodyYaw());
    FirstPersonTarget punchContact{};
    punchContact.id = "target_punch_contact";
    punchContact.position = punchReach->center;
    punchContact.radius = 0.5f;
    pass &= Check(aimPlayer.SpawnTarget(punchContact),
        "A Punch aim target can be spawned at the reach hitbox");
    aimList.Clear();
    DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
        AimGuideMode::PunchTrajectory);
    pass &= Check(CountAimCommands(aimList, 1.0f, 0.18f, 0.18f, 0.95f) == 96 &&
        CountAimCommands(aimList, 0.96f, 0.96f, 0.94f, 0.90f) == 0,
        "Each Punch reach circle turns red on predicted contact");
    TutorialSession hiddenTargets;
    hiddenTargets.Start({});
    aimList.Clear();
    DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
        AimGuideMode::PunchTrajectory, false, nullptr, &hiddenTargets);
    pass &= Check(CountAimCommands(aimList, 1.0f, 0.18f, 0.18f, 0.95f) == 0 &&
        CountAimCommands(aimList, 0.20f, 0.85f, 1.0f, 0.55f) == 48,
        "Hidden tutorial targets cannot trigger an aim contact");
    aimPlayer.RemoveTarget("target_punch_contact");
    for (int tick = 0; tick < 40; ++tick)
        aimPlayer.Update(1.0 / 60.0, aimPunchInput, 0.0f, 0.0f);
    aimList.Clear();
    DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
        AimGuideMode::PunchTrajectory);
    pass &= Check(CountAimCommands(aimList, 0.20f, 0.85f, 1.0f, 0.95f) == 48 &&
        CountAimCommands(aimList, 1.0f, 0.55f, 0.12f, 0.95f) == 48,
        "Fully charged Punch circles become stronger without moving the hitbox");
    aimPlayer.Update(1.0 / 60.0, aimPunchInput, 120.0f, 0.0f);
    float interpolatedX[3]{};
    for (int index = 0; index < 3; ++index) {
        aimScene.interpolationAlpha = index * 0.5f;
        aimList.Clear();
        DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
            AimGuideMode::PunchTrajectory);
        interpolatedX[index] = MeanAimX(aimList,
            0.20f, 0.85f, 1.0f, 0.95f);
    }
    pass &= Check(aimPlayer.GetPlayer().GetPreviousBodyYaw() !=
            aimPlayer.GetPlayer().GetBodyYaw() &&
        std::abs(interpolatedX[0] - interpolatedX[2]) > 0.1f &&
        interpolatedX[1] > std::min(interpolatedX[0], interpolatedX[2]) &&
        interpolatedX[1] < std::max(interpolatedX[0], interpolatedX[2]),
        "Punch guide interpolates the body turn between fixed updates");
    aimScene.interpolationAlpha = 1.0f;
    aimPlayer.ResetCombatState();
    GameInput chargeRocket{};
    chargeRocket.leftMouseDown = true;
    chargeRocket.rightMouseDown = true;
    aimPlayer.Update(1.0 / 60.0, chargeRocket, 0.0f, 0.0f);
    aimList.Clear();
    DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
        AimGuideMode::PunchTrajectory);
    pass &= Check(CountAimCommands(aimList, 0.20f, 0.85f, 1.0f, 0.55f) == 1 &&
        CountAimCommands(aimList, 1.0f, 0.55f, 0.12f, 0.55f) == 1,
        "Both charging Rocket fists draw their actual flight directions");
    Matrix4x4 aimView{}, aimProjection{};
    const bool cameraReady = TryMakeLookAtLHMatrix(aimScene.cameraPosition,
            aimScene.cameraTarget, aimScene.cameraUp, aimView) &&
        TryMakePerspectiveLHMatrix(aimScene.verticalFovDegrees *
            std::numbers::pi_v<float> / 180.0f, 1280.0f / 720.0f,
            aimScene.nearPlane, aimScene.farPlane, aimProjection);
    pass &= Check(cameraReady, "The aim projection test has a valid camera");
    const RocketAimTrajectory leftRocket = aimPlayer.GetLeftArm().GetRocketAimTrajectory(
        aimPlayer.GetPlayer().GetPosition(), aimPlayer.GetPlayer().GetBodyYaw());
    if (cameraReady) {
        const Matrix4x4 viewProjection = MultiplyMatrices(aimView, aimProjection);
        const Vector3 displayStart{
            leftRocket.start.x + leftRocket.direction.x,
            leftRocket.start.y + leftRocket.direction.y,
            leftRocket.start.z + leftRocket.direction.z};
        const auto expectedStart = ProjectAimPoint(viewProjection,
            displayStart, 1280, 720);
        pass &= Check(HasAimLineEndpoint(aimList, 0.20f, 0.85f,
                expectedStart),
            "Rocket guide starts one world unit ahead of the launch hitbox");
        const Vector3 damageEnd{
            leftRocket.start.x + leftRocket.direction.x * leftRocket.damageDistance,
            leftRocket.start.y + leftRocket.direction.y * leftRocket.damageDistance,
            leftRocket.start.z + leftRocket.direction.z * leftRocket.damageDistance};
        const auto expectedEnd = ProjectAimPoint(viewProjection, damageEnd,
            1280, 720);
        const auto initialEnd = FarAimLineEndpoint(aimList, 0.20f, 0.85f);
        pass &= Check(initialEnd &&
            std::hypot((*initialEnd)[0] - expectedEnd[0],
                (*initialEnd)[1] - expectedEnd[1]) < 1.0f,
            "Rocket line ends at the actual last damaging position");
        ModelInstance displayedFist{};
        displayedFist.id = "left_fist";
        displayedFist.position = aimPlayer.GetLeftArm().GetFistPosition();
        aimScene.models.push_back(displayedFist);
        aimList.Clear();
        DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
            AimGuideMode::RocketCoverage);
        const auto originalCoverageEnd = FarAimLineEndpoint(aimList,
            0.20f, 0.85f);
        const std::vector<UiCommand> originalCoverageCommands =
            aimList.GetCommands();
        const auto leftRingCenters = CoverageRingCenters(aimList,
            0.20f, 0.85f, 0.55f * 0.55f);
        bool sixEvenRings = leftRingCenters.size() == 6;
        for (std::size_t index = 0; sixEvenRings &&
            index < leftRingCenters.size(); ++index) {
            const float ratio = static_cast<float>(index + 2) / 7.0f;
            const float expectedX = expectedStart[0] +
                (expectedEnd[0] - expectedStart[0]) * ratio;
            const float expectedY = expectedStart[1] +
                (expectedEnd[1] - expectedStart[1]) * ratio;
            sixEvenRings &= std::hypot(leftRingCenters[index][0] - expectedX,
                leftRingCenters[index][1] - expectedY) < 1.0f;
        }
        pass &= Check(sixEvenRings &&
            std::hypot(leftRingCenters[0][0] - expectedStart[0],
                leftRingCenters[0][1] - expectedStart[1]) > 10.0f,
            "Coverage skips two near points and draws six rings through the endpoint");
        aimScene.cameraPosition.x = 7.0f;
        aimScene.cameraTarget.x = 7.0f;
        Matrix4x4 edgeView{};
        const bool edgeViewReady = TryMakeLookAtLHMatrix(
            aimScene.cameraPosition, aimScene.cameraTarget,
            aimScene.cameraUp, edgeView);
        aimList.Clear();
        DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
            AimGuideMode::RocketCoverage);
        const auto edgeRings = CoverageRingCenters(aimList,
            0.20f, 0.85f, 0.55f * 0.55f);
        bool independentOfViewportClip = false;
        if (edgeViewReady && !edgeRings.empty()) {
            const Matrix4x4 edgeProjection = MultiplyMatrices(
                edgeView, aimProjection);
            const auto fullStart = ProjectAimPoint(edgeProjection,
                displayStart, 1280, 720);
            const auto fullEnd = ProjectAimPoint(edgeProjection,
                damageEnd, 1280, 720);
            const float expectedFirstX = fullStart[0] +
                (fullEnd[0] - fullStart[0]) * (2.0f / 7.0f);
            const float expectedFirstY = fullStart[1] +
                (fullEnd[1] - fullStart[1]) * (2.0f / 7.0f);
            independentOfViewportClip = fullStart[0] < 0.0f &&
                std::hypot(edgeRings[0][0] - expectedFirstX,
                    edgeRings[0][1] - expectedFirstY) < 1.0f;
        }
        pass &= Check(independentOfViewportClip,
            "Viewport clipping does not compress the Rocket coverage rings");
        aimScene.cameraPosition.x = 0.0f;
        aimScene.cameraTarget.x = 0.0f;
        aimScene.models.back().position.x += 3.0f;
        aimScene.models.back().position.y += 0.1f;
        aimList.Clear();
        DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
            AimGuideMode::RocketCoverage);
        const auto movedCoverageEnd = FarAimLineEndpoint(aimList,
            0.20f, 0.85f);
        bool sameCoverage = originalCoverageCommands.size() ==
            aimList.GetCommands().size();
        for (std::size_t index = 0; sameCoverage &&
            index < originalCoverageCommands.size(); ++index) {
            const UiCommand& before = originalCoverageCommands[index];
            const UiCommand& after = aimList.GetCommands()[index];
            sameCoverage = Near(before.x, after.x) &&
                Near(before.y, after.y) &&
                Near(before.width, after.width) &&
                Near(before.height, after.height) &&
                Near(before.rotationRadians, after.rotationRadians);
        }
        pass &= Check(originalCoverageEnd && movedCoverageEnd &&
            std::hypot((*originalCoverageEnd)[0] - (*movedCoverageEnd)[0],
                (*originalCoverageEnd)[1] - (*movedCoverageEnd)[1]) < 1.0f &&
            sameCoverage,
            "Every Rocket ring stays fixed when the visible fist moves");
        aimList.Clear();
        DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
            AimGuideMode::PunchTrajectory);
        const auto movedLineEnd = FarAimLineEndpoint(aimList, 0.20f, 0.85f);
        pass &= Check(initialEnd && movedLineEnd &&
            std::hypot((*initialEnd)[0] - (*movedLineEnd)[0],
                (*initialEnd)[1] - (*movedLineEnd)[1]) < 1.0f &&
            HasAimLineEndpoint(aimList, 0.20f, 0.85f, expectedStart),
            "Both Rocket line endpoints ignore a fist shift or shake");
        aimScene.models.clear();
    }
    FirstPersonTarget rocketContact{};
    rocketContact.id = "target_rocket_contact_1";
    rocketContact.position = {leftRocket.start.x + leftRocket.direction.x * 8.0f,
        leftRocket.start.y, leftRocket.start.z + leftRocket.direction.z * 8.0f};
    rocketContact.radius = 0.5f;
    pass &= Check(aimPlayer.SpawnTarget(rocketContact),
        "A Rocket aim target can be spawned on its predicted route");
    aimList.Clear();
    DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
        AimGuideMode::PunchTrajectory);
    pass &= Check(CountAimCommands(aimList, 0.20f, 0.85f, 1.0f, 1.0f) >= 1 &&
        CountAimCommands(aimList, 0.96f, 0.96f, 0.94f, 0.90f) == 0,
        "Rocket contact brightens its line without a white marker");
    FirstPersonTarget secondRocketContact = rocketContact;
    secondRocketContact.id = "target_rocket_contact_2";
    secondRocketContact.position.x += leftRocket.direction.x * 5.0f;
    secondRocketContact.position.z += leftRocket.direction.z * 5.0f;
    aimPlayer.SpawnTarget(secondRocketContact);
    aimList.Clear();
    DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
        AimGuideMode::RocketCoverage);
    const int coverageSegments = CountAimCommands(aimList,
        0.20f, 0.85f, 1.0f, 0.55f);
    pass &= Check(coverageSegments >= 16 &&
        aimList.GetCommands().size() <= 2 * (6 * 16 + 2) &&
        CountAimCommands(aimList, 0.96f, 0.96f, 0.94f, 0.90f) == 0,
        "Coverage mode draws bounded rings without white contact markers");
    aimList.Clear();
    DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
        AimGuideMode::CrossAndCoverage);
    pass &= Check(FindRectangle(aimList, 638.5f, 351.0f, 3, 18) >= 0 &&
        CountAimCommands(aimList, 1.0f, 0.18f, 0.18f,
            0.95f * 0.55f) >= 16 &&
        CountAimCommands(aimList, 1.0f, 0.55f, 0.12f,
            0.55f * 0.55f) >= 16,
        "Cross coverage turns the contacting left rings red without changing the right rings");
    aimPlayer.RemoveTarget("target_rocket_contact_1");
    aimPlayer.RemoveTarget("target_rocket_contact_2");
    rocketContact.id = "target_rocket_too_high";
    rocketContact.position.y += 10.0f;
    aimPlayer.SpawnTarget(rocketContact);
    aimList.Clear();
    DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
        AimGuideMode::PunchTrajectory);
    pass &= Check(CountAimCommands(aimList, 0.96f, 0.96f, 0.94f, 0.90f) == 0,
        "A target outside Rocket height does not appear as a contact");
    aimList.Clear();
    DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
        AimGuideMode::CrossAndCoverage);
    pass &= Check(CountAimCommands(aimList, 1.0f, 0.18f, 0.18f,
            0.95f * 0.55f) == 0,
        "Cross coverage restores arm colors when no target intersects the flight path");
    aimPlayer.RemoveTarget("target_rocket_too_high");
    FirstPersonGame ultimateAimPlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    ultimateAimPlayer.EnableUltimate(true);
    for (int tick = 0; tick < 240 &&
        ultimateAimPlayer.GetUltimateState() == UltimateState::Idle; ++tick)
        ultimateAimPlayer.Update(1.0 / 60.0, chargeRocket, 0.0f, 0.0f);
    pass &= Check(ultimateAimPlayer.GetUltimateState() == UltimateState::Forming,
        "Two charged Rocket fists enter Ultimate formation");
    const RocketAimTrajectory leftFormationAim =
        ultimateAimPlayer.GetLeftArm().GetRocketAimTrajectory(
            ultimateAimPlayer.GetPlayer().GetPosition(),
            ultimateAimPlayer.GetPlayer().GetBodyYaw());
    const RocketAimTrajectory rightFormationAim =
        ultimateAimPlayer.GetRightArm().GetRocketAimTrajectory(
            ultimateAimPlayer.GetPlayer().GetPosition(),
            ultimateAimPlayer.GetPlayer().GetBodyYaw());
    FirstPersonTarget leftFormationContact{};
    leftFormationContact.id = "target_left_formation_contact";
    leftFormationContact.position = {
        leftFormationAim.start.x + leftFormationAim.direction.x * 8.0f,
        leftFormationAim.start.y,
        leftFormationAim.start.z + leftFormationAim.direction.z * 8.0f};
    leftFormationContact.radius = 0.5f;
    ultimateAimPlayer.SpawnTarget(leftFormationContact);
    aimList.Clear();
    DrawCombatAimGuide(aimList, ultimateAimPlayer, aimScene, 1280, 720,
        AimGuideMode::CrossAndCoverage);
    pass &= Check(CountAimCommands(aimList, 1.0f, 0.18f, 0.18f,
            0.95f * 0.55f) >= 16 &&
        CountAimCommands(aimList, 1.0f, 0.55f, 0.12f,
            0.95f * 0.55f) >= 16,
        "A contacting left Rocket turns red during formation while right stays orange");
    FirstPersonTarget rightFormationContact = leftFormationContact;
    rightFormationContact.id = "target_right_formation_contact";
    rightFormationContact.position = {
        rightFormationAim.start.x + rightFormationAim.direction.x * 8.0f,
        rightFormationAim.start.y,
        rightFormationAim.start.z + rightFormationAim.direction.z * 8.0f};
    ultimateAimPlayer.SpawnTarget(rightFormationContact);
    aimList.Clear();
    DrawCombatAimGuide(aimList, ultimateAimPlayer, aimScene, 1280, 720,
        AimGuideMode::CrossAndCoverage);
    pass &= Check(CountAimCommands(aimList, 1.0f, 0.18f, 0.18f,
            0.95f * 0.55f) >= 32,
        "Both contacting Rocket guides turn red during formation");
    ultimateAimPlayer.RemoveTarget("target_left_formation_contact");
    ultimateAimPlayer.RemoveTarget("target_right_formation_contact");
    aimList.Clear();
    DrawCombatAimGuide(aimList, ultimateAimPlayer, aimScene, 1280, 720,
        AimGuideMode::CrossAndCoverage);
    pass &= Check(CountAimCommands(aimList, 1.0f, 0.18f, 0.18f,
            0.95f * 0.55f) == 0,
        "Formation guides restore arm colors after targets are removed");
    aimList.Clear();
    DrawCombatAimGuide(aimList, ultimateAimPlayer, aimScene, 1280, 720,
        AimGuideMode::PunchTrajectory);
    pass &= Check(CountAimCommands(aimList, 0.20f, 0.85f, 1.0f, 0.95f) == 1 &&
        CountAimCommands(aimList, 1.0f, 0.55f, 0.12f, 0.95f) == 1,
        "Both Rocket directions remain visible at formation start");
    const auto formationStartEnd = FarAimLineEndpoint(aimList, 0.20f, 0.85f);
    for (int tick = 0; tick < 120 &&
        ultimateAimPlayer.GetUltimateState() == UltimateState::Forming; ++tick)
        ultimateAimPlayer.Update(1.0 / 60.0, chargeRocket, 0.0f, 0.0f);
    aimList.Clear();
    DrawCombatAimGuide(aimList, ultimateAimPlayer, aimScene, 1280, 720,
        AimGuideMode::PunchTrajectory);
    const auto formationMiddleEnd = FarAimLineEndpoint(aimList, 0.20f, 0.85f);
    pass &= Check(formationStartEnd && formationMiddleEnd &&
        std::hypot((*formationStartEnd)[0] - (*formationMiddleEnd)[0],
            (*formationStartEnd)[1] - (*formationMiddleEnd)[1]) < 1.0f,
        "Ultimate formation does not pull the Rocket ray inward");
    aimList.Clear();
    DrawCombatAimGuide(aimList, ultimateAimPlayer, aimScene, 1280, 720,
        AimGuideMode::RocketCoverage);
    pass &= Check(ultimateAimPlayer.GetUltimateState() == UltimateState::Forming &&
        ultimateAimPlayer.GetUltimateFormationRatio() > 0.0f &&
        !aimList.GetCommands().empty() &&
        CountAimCommands(aimList, 0.96f, 0.96f, 0.94f, 0.90f) == 0,
        "Coverage remains visible during formation without hit markers");
    for (int tick = 0; tick < 120 &&
        ultimateAimPlayer.GetUltimateState() == UltimateState::Forming; ++tick)
        ultimateAimPlayer.Update(1.0 / 60.0, chargeRocket, 0.0f, 0.0f);
    aimList.Clear();
    DrawCombatAimGuide(aimList, ultimateAimPlayer, aimScene, 1280, 720,
        AimGuideMode::PunchTrajectory);
    pass &= Check(ultimateAimPlayer.GetUltimateState() == UltimateState::Ready &&
        aimList.GetCommands().empty(),
        "Rocket guides disappear when the combined fist becomes ready");
    for (const std::pair<int, int> resolution : {
            std::pair{1600, 900}, std::pair{1600, 1000},
            std::pair{2560, 1080}}) {
        aimList.Clear();
        DrawCombatAimGuide(aimList, aimPlayer, aimScene,
            resolution.first, resolution.second,
            AimGuideMode::PunchTrajectory);
        bool insideViewport = aimList.GetCommands().size() == 2;
        const UiLayout layout(static_cast<float>(resolution.first),
            static_cast<float>(resolution.second));
        for (const UiCommand& command : aimList.GetCommands()) {
            const UiBounds bounds = layout.Map(command);
            const float centerX = bounds.left + bounds.width * 0.5f;
            const float centerY = bounds.top + bounds.height * 0.5f;
            insideViewport &= centerX >= 0.0f &&
                centerX <= resolution.first && centerY >= 0.0f &&
                centerY <= resolution.second;
        }
        pass &= Check(insideViewport,
            "Rocket guides project into 16:9, 16:10 and ultrawide viewports");
    }
    aimScene.cameraPosition.x = 10.0f;
    aimScene.cameraTarget.x = 10.0f;
    aimList.Clear();
    DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
        AimGuideMode::PunchTrajectory);
    bool clippedToLeftEdge = false;
    for (const UiCommand& command : aimList.GetCommands()) {
        if (!Near(command.color.r, 0.20f) ||
            !Near(command.color.g, 0.85f)) continue;
        const float centerX = command.x + command.width * 0.5f;
        const float halfDx = std::cos(command.rotationRadians) *
            command.width * 0.5f;
        clippedToLeftEdge |= std::abs(centerX - halfDx) < 1.0f ||
            std::abs(centerX + halfDx) < 1.0f;
    }
    pass &= Check(clippedToLeftEdge,
        "An offscreen Rocket launch point clips its line at the viewport edge");
    aimScene.cameraPosition.x = 0.0f;
    aimScene.cameraTarget.x = 0.0f;
    aimList.Clear();
    DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1600, 900,
        AimGuideMode::PunchTrajectory, true);
    pass &= Check(aimList.GetCommands().empty(),
        "Third-person view hides the new trajectory guide");
    ModelInstance cockpitAim{};
    cockpitAim.id = "fullgame_cockpit";
    cockpitAim.position = {0.0f, 5.85f, 2.0f};
    cockpitAim.initialXDegrees = 0.0f;
    cockpitAim.initialYDegrees = 0.0f;
    cockpitAim.rotationXDegreesPerSecond = 0.0f;
    cockpitAim.rotationYDegreesPerSecond = 0.0f;
    aimScene.models.push_back(cockpitAim);
    aimList.Clear();
    DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
        AimGuideMode::CrossAndCoverage);
    pass &= Check(FindRectangle(aimList, 638.5f, 351.0f, 3, 18) >= 0 &&
        CountAimCommands(aimList, 0.96f, 0.96f, 0.94f, 0.90f) == 4,
        "Default cross coverage includes the cockpit body-forward X");
    aimList.Clear();
    DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
        AimGuideMode::CrossAndCoverage, true);
    pass &= Check(aimList.GetCommands().empty(),
        "Third-person view hides the combined reticle, cockpit X and guides");
    aimList.Clear();
    DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
        AimGuideMode::Legacy);
    pass &= Check(FindRectangle(aimList, 638.5f, 351.0f, 3, 18) >= 0 &&
        CountAimCommands(aimList, 0.96f, 0.96f, 0.94f, 0.90f) == 4,
        "Legacy mode keeps the pilot cross and projects the cockpit X");
    bool xOutsideCross = true;
    int xSegments = 0;
    for (const UiCommand& command : aimList.GetCommands()) {
        if (Near(command.color.r, 0.96f) &&
            Near(command.color.g, 0.96f)) {
            const float centerX = command.x + command.width * 0.5f;
            const float centerY = command.y + command.height * 0.5f;
            const float halfX = std::cos(command.rotationRadians) *
                command.width * 0.5f;
            const float halfY = std::sin(command.rotationRadians) *
                command.width * 0.5f;
            for (const auto endpoint : {
                    std::array{centerX - halfX, centerY - halfY},
                    std::array{centerX + halfX, centerY + halfY}})
                xOutsideCross &= std::abs(endpoint[0] - 640.0f) >= 12.5f &&
                    std::abs(endpoint[1] - 360.0f) >= 12.5f;
            ++xSegments;
        }
    }
    pass &= Check(xSegments == 4 && xOutsideCross,
        "The four body-forward X arms stay outside the pilot cross");
    aimScene.models.front().position.x = 1.0f;
    aimList.Clear();
    DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
        AimGuideMode::Legacy);
    float bodyAimX = 0.0f;
    for (const UiCommand& command : aimList.GetCommands())
        if (Near(command.color.r, 0.96f) &&
            Near(command.color.g, 0.96f))
            bodyAimX += command.x + command.width * 0.5f;
    bodyAimX /= 4.0f;
    pass &= Check(bodyAimX > 640.0f,
        "The cockpit X follows the body mount rather than the screen center");
    aimScene.models.front().meshIndex = 1;
    aimList.Clear();
    DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
        AimGuideMode::Legacy);
    pass &= Check(CountAimCommands(aimList, 0.96f, 0.96f, 0.94f, 0.90f) == 4,
        "Full and bodyless cockpit models share the same X mount");
    aimList.Clear();
    DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
        AimGuideMode::CrossAndCoverage);
    pass &= Check(CountAimCommands(aimList, 0.96f, 0.96f, 0.94f, 0.90f) == 4,
        "Combined mode keeps the cockpit X with the bodyless model");
    aimScene.models.clear();
    aimList.Clear();
    DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
        AimGuideMode::Legacy);
    pass &= Check(CountAimCommands(aimList, 0.96f, 0.96f, 0.94f, 0.90f) == 0,
        "Hiding the cockpit removes its body-forward X");
    aimList.Clear();
    DrawCombatAimGuide(aimList, aimPlayer, aimScene, 1280, 720,
        AimGuideMode::CrossAndCoverage);
    pass &= Check(FindRectangle(aimList, 638.5f, 351.0f, 3, 18) >= 0 &&
        CountAimCommands(aimList, 0.96f, 0.96f, 0.94f, 0.90f) == 0,
        "Hiding the cockpit removes X but keeps the combined center cross");
    const Vector3 radarOrigin{0.0f, 0.0f, 0.0f};
    const RadarPoint front = ProjectRadarContact(radarOrigin, 0.0f,
        {0.0f, 0.0f, 20.0f});
    const RadarPoint right = ProjectRadarContact(radarOrigin, 0.0f,
        {20.0f, 0.0f, 0.0f});
    const RadarPoint back = ProjectRadarContact(radarOrigin, 0.0f,
        {0.0f, 0.0f, -20.0f});
    const RadarPoint left = ProjectRadarContact(radarOrigin, 0.0f,
        {-20.0f, 0.0f, 0.0f});
    pass &= Check(front.visible && Near(front.x, 1165.0f) &&
        Near(front.y, 502.5f) && right.visible && Near(right.x, 1202.5f) &&
        Near(right.y, 540.0f) && back.visible &&
        Near(back.y, 577.5f) && left.visible && Near(left.x, 1127.5f),
        "Radar maps cardinal directions relative to body forward");
    constexpr float halfTurn = 3.14159265f;
    const RadarPoint turned = ProjectRadarContact(radarOrigin, halfTurn,
        {0.0f, 0.0f, -20.0f});
    const RadarPoint coincident = ProjectRadarContact(radarOrigin, 0.0f,
        {0.0f, 0.0f, 0.0f});
    const RadarPoint near = ProjectRadarContact(radarOrigin, 0.0f,
        {0.0f, 0.0f, 1.0f});
    const RadarPoint edge = ProjectRadarContact(radarOrigin, 0.0f,
        {0.0f, 0.0f, 40.0f});
    const RadarPoint beyond = ProjectRadarContact(radarOrigin, 0.0f,
        {0.0f, 0.0f, 40.01f});
    pass &= Check(turned.visible && Near(turned.y, 502.5f) &&
        coincident.visible && Near(coincident.x, 1165.0f) &&
        Near(coincident.y, 540.0f) && near.visible &&
        Near(near.y, 538.125f) && edge.visible &&
        Near(edge.y, 465.0f) && !beyond.visible,
        "Radar maps 0 to 40 units from the center to the enlarged outer ring");
    const RadarPoint directionFront = ProjectDirectionRingContact(
        radarOrigin, 0.0f, {0.0f, 0.0f, 20.0f});
    const RadarPoint directionRight = ProjectDirectionRingContact(
        radarOrigin, 0.0f, {20.0f, 0.0f, 0.0f});
    const RadarPoint directionBack = ProjectDirectionRingContact(
        radarOrigin, 0.0f, {0.0f, 0.0f, -20.0f});
    const RadarPoint directionLeft = ProjectDirectionRingContact(
        radarOrigin, 0.0f, {-20.0f, 0.0f, 0.0f});
    const RadarPoint directionFar = ProjectDirectionRingContact(
        radarOrigin, 0.0f, {0.0f, 0.0f, 200.0f});
    const RadarPoint directionTurned = ProjectDirectionRingContact(
        radarOrigin, halfTurn * 0.5f, {20.0f, 0.0f, 0.0f});
    const RadarPoint directionCoincident = ProjectDirectionRingContact(
        radarOrigin, 0.0f, radarOrigin);
    pass &= Check(directionFront.visible && Near(directionFront.x, 640.0f) &&
        Near(directionFront.y, 300.0f) && directionRight.visible &&
        Near(directionRight.x, 700.0f) && Near(directionRight.y, 360.0f) &&
        directionBack.visible && Near(directionBack.y, 420.0f) &&
        directionLeft.visible && Near(directionLeft.x, 580.0f) &&
        directionFar.visible && Near(directionFar.y, 300.0f) &&
        directionTurned.visible && Near(directionTurned.y, 300.0f) &&
        !directionCoincident.visible,
        "Direction ring uses camera yaw and a fixed radius without a range limit");
    UiDrawList directionList;
    DrawCombatDirectionRingContacts(directionList, radarOrigin, 0.0f,
        {{"enemy", RadarContactKind::Enemy, {0, 0, 20}, {0, 0, 20}},
         {"boss", RadarContactKind::Boss, {100, 0, 0}, {100, 0, 0}},
         {"projectile", RadarContactKind::Projectile,
             {0, 0, -20}, {0, 0, -20}},
         {"target", RadarContactKind::Target, {-20, 0, 0}, {-20, 0, 0}},
         {"overlap", RadarContactKind::Projectile,
             {0, 0, 40}, {0, 0, 40}},
         {"enemy", RadarContactKind::Enemy, {0, 0, 20}, {0, 0, 20}},
         {"coincident", RadarContactKind::Target, {}, {}}}, 1.0f);
    int directionMarkers = 0;
    int frontMarkers = 0;
    bool enemyTint = false;
    bool projectileTint = false, targetTint = false;
    for (const UiCommand& command : directionList.GetCommands()) {
        if (command.image != "white1x1.png" ||
            !Near(command.width, 7.0f) || !Near(command.height, 7.0f) ||
            !Near(command.color.a, 0.70f)) continue;
        ++directionMarkers;
        if (Near(command.x, 636.5f) && Near(command.y, 296.5f))
            ++frontMarkers;
        enemyTint |= command.color.r < 0.1f;
        projectileTint |= command.color.r > 0.9f && command.color.g < 0.2f;
        targetTint |= command.color.g > 0.8f && command.color.b > 0.8f;
    }
    pass &= Check(CountRingSegments(directionList, 640.0f, 360.0f,
            60.0f, UiPlacement::Safe) == 48 &&
        directionMarkers == 4 && frontMarkers == 2 &&
        enemyTint && projectileTint && targetTint &&
        FindDiamond(directionList, 700.0f, 360.0f, 8.0f, 1.0f) >= 0 &&
        FindDiamond(directionList, 700.0f, 360.0f, 5.0f, 0.70f) >= 0 &&
        FindRectangle(directionList, 635.5f, 295.5f, 9, 9, 0.55f) >= 0,
        "Direction ring uses translucent type colors, outlines and ID deduplication");
    UiDrawList overlappingDirection;
    DrawCombatDirectionRingContacts(overlappingDirection, radarOrigin, 0.0f,
        {{"boss", RadarContactKind::Boss, {0, 0, 30}, {0, 0, 30}},
         {"enemy", RadarContactKind::Enemy, {0, 0, 20}, {0, 0, 20}}}, 1.0f);
    const int directionEnemy = FindRectangle(overlappingDirection,
        636.5f, 296.5f, 7.0f, 7.0f, 0.70f);
    const int directionBoss = FindDiamond(overlappingDirection,
        640.0f, 300.0f, 8.0f, 1.0f);
    pass &= Check(directionEnemy >= 0 && directionBoss > directionEnemy,
        "Direction ring draws the Boss diamond above overlapping enemies");
    UiDrawList directionInterpolation;
    const RadarContact directionMoving{"moving", RadarContactKind::Target,
        {0.0f, 0.0f, 20.0f}, {20.0f, 0.0f, 0.0f}};
    DrawCombatDirectionRingContacts(directionInterpolation, radarOrigin,
        0.0f, {directionMoving}, 0.5f);
    const RadarPoint directionMiddle = ProjectDirectionRingContact(
        radarOrigin, 0.0f, {10.0f, 0.0f, 10.0f});
    pass &= Check(FindRectangle(directionInterpolation,
            directionMiddle.x - 3.5f, directionMiddle.y - 3.5f,
            7.0f, 7.0f, 0.70f) >= 0,
        "Direction ring interpolates target display positions");
    FirstPersonGame lookPlayer(GameConfig{}, {0.0f, 2.0f, 0.0f},
        std::vector<FirstPersonTarget>{});
    lookPlayer.SpawnTarget({"target_look", {0.0f, 2.0f, 20.0f}});
    lookPlayer.UpdateLookOnly(120.0f, 0.0f);
    UiDrawList lookList;
    DrawCombatRadar(lookList, lookPlayer, nullptr, nullptr, 1.0f);
    const RadarPoint lookDirection = ProjectDirectionRingContact(
        lookPlayer.GetPlayer().GetPosition(),
        lookPlayer.GetCamera().GetYaw(), {0.0f, 2.0f, 20.0f});
    pass &= Check(std::abs(lookPlayer.GetCamera().GetYaw() -
            lookPlayer.GetPlayer().GetBodyYaw()) > 0.1f &&
        FindRectangle(lookList, lookDirection.x - 3.5f,
            lookDirection.y - 3.5f, 7.0f, 7.0f, 0.70f) >= 0 &&
        FindRectangle(lookList, 1161.5f, 499.0f,
            7.0f, 7.0f) >= 0,
        "Direction ring follows camera yaw while the right radar uses body yaw");
    lookPlayer.RemoveTarget("target_look");
    lookList.Clear();
    DrawCombatRadar(lookList, lookPlayer, nullptr, nullptr, 1.0f);
    pass &= Check(FindRectangle(lookList, lookDirection.x - 3.5f,
            lookDirection.y - 3.5f, 7.0f, 7.0f, 0.70f) < 0,
        "Removed targets disappear from the direction ring");
    pass &= Check(NextRadarDisplayMode(RadarDisplayMode::CenterOnly) ==
            RadarDisplayMode::CornerOnly &&
        NextRadarDisplayMode(RadarDisplayMode::CornerOnly) ==
            RadarDisplayMode::Both &&
        NextRadarDisplayMode(RadarDisplayMode::Both) ==
            RadarDisplayMode::None &&
        NextRadarDisplayMode(RadarDisplayMode::None) ==
            RadarDisplayMode::CenterOnly,
        "Radar modes cycle from the default center-only state");
    for (const RadarDisplayMode mode : {RadarDisplayMode::None,
            RadarDisplayMode::CenterOnly, RadarDisplayMode::CornerOnly,
            RadarDisplayMode::Both}) {
        lookList.Clear();
        DrawCombatRadar(lookList, lookPlayer, nullptr, nullptr, 1.0f, mode);
        const bool corner = HasRightRadar(lookList);
        const bool center = CountRingSegments(lookList, 640.0f, 360.0f,
            60.0f, UiPlacement::Safe) == 48;
        pass &= Check(corner == (mode == RadarDisplayMode::CornerOnly ||
                mode == RadarDisplayMode::Both) &&
            center == (mode == RadarDisplayMode::CenterOnly ||
                mode == RadarDisplayMode::Both),
            "Each radar mode draws only the requested display");
    }
    for (const auto [width, height] : {
            std::pair{1280.0f, 720.0f}, std::pair{1600.0f, 900.0f},
            std::pair{2560.0f, 1080.0f}}) {
        const UiLayout layout(width, height);
        const int topMarker = FindRectangle(directionList,
            636.5f, 296.5f, 7.0f, 7.0f, 0.70f);
        if (topMarker < 0) { pass = false; continue; }
        const UiBounds bounds = layout.Map(
            directionList.GetCommands()[topMarker]);
        pass &= Check(Near(bounds.left + bounds.width * 0.5f,
                width * 0.5f) &&
            Near(bounds.top + bounds.height * 0.5f,
                height * 0.5f - 60.0f * layout.safeScale),
            "Direction ring stays centered at each tested output size");
    }
    UiDrawList radarList;
    radarList.SetTextShadowEnabled(true);
    DrawCombatRadarContacts(radarList, radarOrigin, 0.0f,
        {{"enemy", RadarContactKind::Enemy, {0, 0, 20}, {0, 0, 20}},
         {"boss", RadarContactKind::Boss, {20, 0, 0}, {20, 0, 0}},
         {"projectile", RadarContactKind::Projectile, {0, 0, -20}, {0, 0, -20}},
         {"target", RadarContactKind::Target, {-20, 0, 0}, {-20, 0, 0}},
         {"enemy", RadarContactKind::Enemy, {0, 0, 20}, {0, 0, 20}}}, 1.0f);
    const int enemyMarker = FindRectangle(radarList, 1161.5f, 499.0f, 7, 7);
    const int bossMarker = FindDiamond(radarList,
        1202.5f, 540.0f, 5.0f, 1.0f);
    const int bossOutline = FindDiamond(radarList,
        1202.5f, 540.0f, 8.0f, 1.0f);
    const int projectileMarker = FindRectangle(radarList, 1161.5f, 574.0f, 7, 7);
    const int targetMarker = FindRectangle(radarList, 1124.0f, 536.5f, 7, 7);
    const int radarCross = FindRectangle(radarList,
        1164.25f, 535.5f, 1.5f, 9.0f);
    UiDrawList reticleList;
    DrawCombatReticle(reticleList);
    const int verticalCross = FindRectangle(reticleList,
        638.5f, 351.0f, 3, 18);
    int markerCount = 0;
    int outerRingSegments = 0;
    for (const UiCommand& command : radarList.GetCommands())
        if (command.image == "white1x1.png" && Near(command.width, 7.0f) &&
            Near(command.height, 7.0f)) ++markerCount;
    for (const UiCommand& command : radarList.GetCommands()) {
        if (command.image != "white1x1.png" ||
            !Near(command.height, 1.0f) ||
            !Near(command.color.a, 0.25f)) continue;
        const float radius = std::hypot(command.x + command.width * 0.5f -
            1165.0f, command.y + command.height * 0.5f - 540.0f);
        if (std::abs(radius - 75.0f) < 0.01f) ++outerRingSegments;
    }
    pass &= Check(verticalCross >= 0 && radarCross >= 0 &&
        FindRectangle(radarList, 1160.5f, 539.25f, 9, 1.5f) >= 0 &&
        FindRectangle(radarList, 638.5f, 351.0f, 3, 18) < 0 &&
        FindRectangle(reticleList, 631.0f, 358.5f, 18, 3) >= 0 &&
        FindText(radarList, "FWD", 1151.5f, 440.0f) >= 0 &&
        FindText(radarList, "FWD", 1152.5f, 441.0f) >= 0 &&
        markerCount == 3 && outerRingSegments == 48 &&
        CountRingSegments(radarList, 1165.0f, 540.0f,
            23.0f, UiPlacement::RightEdge) == 0 &&
        enemyMarker >= 0 && bossMarker >= 0 && bossOutline >= 0 &&
        projectileMarker >= 0 && targetMarker >= 0 &&
        Near(radarList.GetCommands()[0].color.a, 0.25f) &&
        radarList.GetCommands()[0].placement == UiPlacement::RightEdge &&
        radarList.GetCommands()[enemyMarker].placement == UiPlacement::RightEdge &&
        reticleList.GetCommands()[verticalCross].placement == UiPlacement::Safe &&
        radarList.GetCommands()[enemyMarker].color.r < 0.1f &&
        Near(radarList.GetCommands()[bossMarker].color.r, 0.0f) &&
        Near(radarList.GetCommands()[bossMarker].color.g, 0.0f) &&
        Near(radarList.GetCommands()[bossMarker].color.b, 0.0f) &&
        Near(radarList.GetCommands()[bossOutline].color.r, 1.0f) &&
        Near(radarList.GetCommands()[bossOutline].color.g, 1.0f) &&
        Near(radarList.GetCommands()[bossOutline].color.b, 1.0f) &&
        radarList.GetCommands()[projectileMarker].color.r > 0.9f &&
        radarList.GetCommands()[targetMarker].color.g > 0.8f,
        "Right-edge radar has one enlarged ring and a center cross; the reticle is separate");
    UiDrawList overlappingRadar;
    DrawCombatRadarContacts(overlappingRadar, radarOrigin, 0.0f,
        {{"boss", RadarContactKind::Boss, {0, 0, 20}, {0, 0, 20}},
         {"enemy", RadarContactKind::Enemy, {0, 0, 20}, {0, 0, 20}}}, 1.0f);
    const int radarEnemy = FindRectangle(overlappingRadar,
        1161.5f, 499.0f, 7.0f, 7.0f);
    const int radarBoss = FindDiamond(overlappingRadar,
        1165.0f, 502.5f, 8.0f, 1.0f);
    pass &= Check(radarEnemy >= 0 && radarBoss > radarEnemy,
        "Right-edge radar draws the Boss diamond above overlapping enemies");
    const int forwardShadow = FindText(radarList, "FWD", 1152.5f, 441.0f);
    const int forwardText = FindText(radarList, "FWD", 1151.5f, 440.0f);
    pass &= Check(forwardShadow >= 0 && forwardText == forwardShadow + 3 &&
        Near(radarList.GetCommands()[forwardShadow].color.a, 0.75f * 0.78f) &&
        Near(radarList.GetCommands()[forwardText].color.a, 0.75f),
        "FWD receives one shared HUD shadow, not a duplicated label");
    if (enemyMarker >= 0 && verticalCross >= 0) for (const auto [width, height] : {
            std::pair{1280.0f, 720.0f}, std::pair{1600.0f, 900.0f},
            std::pair{1600.0f, 1000.0f}, std::pair{2560.0f, 1080.0f}}) {
        const UiLayout layout(width, height);
        const UiBounds marker = layout.Map(radarList.GetCommands()[enemyMarker]);
        const UiBounds cross = layout.Map(reticleList.GetCommands()[verticalCross]);
        const float radarCenterX = marker.left + marker.width * 0.5f;
        const float crossCenterX = cross.left + cross.width * 0.5f;
        const float crossCenterY = cross.top + cross.height * 0.5f;
        pass &= Check(Near(width - (radarCenterX + 75.0f * layout.safeScale),
                40.0f * layout.safeScale) &&
            Near(crossCenterX, width * 0.5f) &&
            Near(crossCenterY, height * 0.5f) &&
            (540.0f + 75.0f) * layout.safeScale +
                layout.safeOffsetY <
                690.0f * layout.safeScale + layout.safeOffsetY,
            "Radar stays near the right edge and clear of the tutorial prompt");
    }
    FirstPersonGame radarPlayer(GameConfig{}, {0.0f, 2.0f, 0.0f},
        std::vector<FirstPersonTarget>{});
    radarPlayer.SpawnTarget({"target_radar", {0.0f, 0.0f, 10.0f}});
    pass &= Check(CollectRadarContacts(radarPlayer, nullptr, nullptr).size() == 1,
        "Radar includes visible training targets");
    radarPlayer.RemoveTarget("target_radar");
    pass &= Check(CollectRadarContacts(radarPlayer, nullptr, nullptr).empty(),
        "Radar removes targets with the gameplay target ID");
    TutorialSession radarTutorial;
    radarPlayer.SpawnTarget({"target_hidden", {0.0f, 0.0f, 10.0f}});
    pass &= Check(CollectRadarContacts(radarPlayer, nullptr,
            &radarTutorial).empty(),
        "Radar omits tutorial targets before their combat steps");
    radarPlayer.SpawnTarget({"target_training_missile", {0.0f, 0.0f, 12.0f},
        1, {}, false, 0.45f, 1.0f, TargetDisplayKind::Projectile});
    const auto defenseContacts = CollectRadarContacts(radarPlayer, nullptr,
        &radarTutorial);
    pass &= Check(defenseContacts.size() == 1 &&
        defenseContacts[0].kind == RadarContactKind::Projectile,
        "Radar classifies the visible training missile as a projectile");
    UiDrawList interpolated;
    const RadarContact moving{"moving", RadarContactKind::Projectile,
        {0.0f, 0.0f, 20.0f}, {20.0f, 0.0f, 0.0f}};
    DrawCombatRadarContacts(interpolated, radarOrigin, 0.0f, {moving}, 0.0f);
    const bool atPrevious = FindRectangle(interpolated,
        1161.5f, 499.0f, 7.0f, 7.0f) >= 0;
    DrawCombatRadarContacts(interpolated, radarOrigin, 0.0f, {moving}, 0.5f);
    const RadarPoint middlePoint = ProjectRadarContact(radarOrigin, 0.0f,
        {10.0f, 0.0f, 10.0f});
    const bool atMiddle = FindRectangle(interpolated,
        middlePoint.x - 3.5f, middlePoint.y - 3.5f,
        7.0f, 7.0f) >= 0;
    DrawCombatRadarContacts(interpolated, radarOrigin, 0.0f, {moving}, 1.0f);
    pass &= Check(atPrevious && atMiddle &&
        FindRectangle(interpolated, 1199.0f, 536.5f, 7.0f, 7.0f) >= 0,
        "Radar interpolates display positions without changing simulation data");
    FirstPersonGame rayPlayer(GameConfig{}, {0.0f, 2.0f, 0.0f},
        std::vector<FirstPersonTarget>{});
    UiDrawList rays;
    DrawCombatRadar(rays, rayPlayer, nullptr, nullptr, 1.0f);
    const int leftRay = FindRadarRay(rays, {0.20f, 0.85f, 1.0f, 0.58f});
    const int rightRay = FindRadarRay(rays, {1.0f, 0.55f, 0.12f, 0.58f});
    pass &= Check(leftRay >= 0 && rightRay >= 0 &&
        rays.GetCommands()[leftRay].placement == UiPlacement::RightEdge &&
        rays.GetCommands()[rightRay].placement == UiPlacement::RightEdge,
        "Both available arms show their Rocket flight paths");
    const Vector3 rayPosition = rayPlayer.GetPlayer().GetPosition();
    const RocketAimTrajectory leftAim = rayPlayer.GetLeftArm().GetRocketAimTrajectory(
        rayPosition, rayPlayer.GetPlayer().GetBodyYaw());
    const RocketAimTrajectory rightAim = rayPlayer.GetRightArm().GetRocketAimTrajectory(
        rayPosition, rayPlayer.GetPlayer().GetBodyYaw());
    const auto atDistance = [](const RocketAimTrajectory& aim, float distance) {
        return Vector3{aim.start.x + aim.direction.x * distance,
            aim.start.y + aim.direction.y * distance,
            aim.start.z + aim.direction.z * distance};
    };
    const RadarPoint leftStart = ProjectRadarContact(rayPosition, 0.0f,
        leftAim.start);
    const RadarPoint leftMiddle = ProjectRadarContact(rayPosition, 0.0f,
        atDistance(leftAim, 10.0f));
    const RadarPoint rightStart = ProjectRadarContact(rayPosition, 0.0f,
        rightAim.start);
    const RadarPoint rightMiddle = ProjectRadarContact(rayPosition, 0.0f,
        atDistance(rightAim, 10.0f));
    pass &= Check(leftStart.visible && rightStart.visible &&
        std::abs(leftStart.x - rightStart.x) > 3.0f &&
        RadarRayCovers(rays, {0.20f, 0.85f, 1.0f, 0.58f}, leftStart) &&
        RadarRayCovers(rays, {0.20f, 0.85f, 1.0f, 0.58f}, leftMiddle) &&
        RadarRayCovers(rays, {1.0f, 0.55f, 0.12f, 0.58f}, rightStart) &&
        RadarRayCovers(rays, {1.0f, 0.55f, 0.12f, 0.58f}, rightMiddle),
        "Each radar line follows its world-space Rocket trajectory");
    bool raysStayInsideRadar = true;
    for (const UiCommand& command : rays.GetCommands()) {
        if (command.image != "white1x1.png" ||
            !Near(command.height, 1.5f) ||
            !Near(command.color.a, 0.58f)) continue;
        const float middleX = command.x + command.width * 0.5f;
        const float middleY = command.y + command.height * 0.5f;
        const float halfX = std::cos(command.rotationRadians) *
            command.width * 0.5f;
        const float halfY = std::sin(command.rotationRadians) *
            command.width * 0.5f;
        raysStayInsideRadar &= std::hypot(middleX - halfX - 1165.0f,
            middleY - halfY - 540.0f) <= 75.01f &&
            std::hypot(middleX + halfX - 1165.0f,
                middleY + halfY - 540.0f) <= 75.01f;
    }
    pass &= Check(raysStayInsideRadar,
        "Rocket flight path segments stop at the radar's 40-unit boundary");
    const Vector3 lineTargetPosition = atDistance(leftAim, 10.0f);
    const RadarPoint lineTargetPoint = ProjectRadarContact(rayPosition, 0.0f,
        lineTargetPosition);
    rayPlayer.SpawnTarget({"target_on_left_line", lineTargetPosition});
    rays.Clear();
    DrawCombatRadar(rays, rayPlayer, nullptr, nullptr, 1.0f);
    const int coveredMarker = FindRectangle(rays,
        lineTargetPoint.x - 3.5f, lineTargetPoint.y - 3.5f,
        7.0f, 7.0f);
    const int coveredRay = FindRadarRay(rays,
        {0.20f, 0.85f, 1.0f, 0.58f});
    pass &= Check(lineTargetPoint.visible &&
        coveredRay >= 0 && coveredMarker > coveredRay &&
        RadarRayCovers(rays, {0.20f, 0.85f, 1.0f, 0.58f}, lineTargetPoint) &&
        HasAimOutline(rays, lineTargetPoint, 13.0f,
            {0.20f, 0.85f, 1.0f, 0.95f}) &&
        !HasAimOutline(rays, lineTargetPoint, 17.0f,
            {1.0f, 0.55f, 0.12f, 0.95f}),
        "A target on the left flight path gets only a left aim outline");
    rayPlayer.RemoveTarget("target_on_left_line");
    const Vector3 highTargetPosition{lineTargetPosition.x,
        lineTargetPosition.y + 5.0f, lineTargetPosition.z};
    rayPlayer.SpawnTarget({"target_above_left_line", highTargetPosition});
    rays.Clear();
    DrawCombatRadar(rays, rayPlayer, nullptr, nullptr, 1.0f);
    pass &= Check(!HasAimOutline(rays, lineTargetPoint, 13.0f,
            {0.20f, 0.85f, 1.0f, 0.95f}),
        "A target above the Rocket hitbox is not marked as hittable");
    rayPlayer.RemoveTarget("target_above_left_line");
    const Vector3 offPathPosition{lineTargetPosition.x - 4.0f,
        lineTargetPosition.y, lineTargetPosition.z};
    const RadarPoint offPathPoint = ProjectRadarContact(rayPosition, 0.0f,
        offPathPosition);
    rayPlayer.SpawnTarget({"target_off_path", offPathPosition});
    rays.Clear();
    DrawCombatRadar(rays, rayPlayer, nullptr, nullptr, 1.0f);
    pass &= Check(!HasAimOutline(rays, offPathPoint, 13.0f,
            {0.20f, 0.85f, 1.0f, 0.95f}) &&
        !HasAimOutline(rays, offPathPoint, 17.0f,
            {1.0f, 0.55f, 0.12f, 0.95f}),
        "Targets outside both Rocket hitboxes have no aim outline");
    rayPlayer.RemoveTarget("target_off_path");
    const Vector3 middleTargetPosition{
        (leftAim.start.x + rightAim.start.x) * 0.5f,
        leftAim.start.y, atDistance(leftAim, 10.0f).z};
    const RadarPoint bothPoint = ProjectRadarContact(rayPosition, 0.0f,
        middleTargetPosition);
    rayPlayer.SpawnTarget({"target_for_both", middleTargetPosition, 1,
        middleTargetPosition, false, 2.0f});
    rays.Clear();
    DrawCombatRadar(rays, rayPlayer, nullptr, nullptr, 1.0f);
    pass &= Check(HasAimOutline(rays, bothPoint, 13.0f,
            {0.20f, 0.85f, 1.0f, 0.95f}) &&
        HasAimOutline(rays, bothPoint, 17.0f,
            {1.0f, 0.55f, 0.12f, 0.95f}),
        "A wide target in both hitboxes gets both arm outlines");
    rayPlayer.RemoveTarget("target_for_both");
    GameInput chargeLeftPunch{};
    chargeLeftPunch.leftPunchKeyDown = true;
    rayPlayer.Update(1.0 / 60.0, chargeLeftPunch, 0.0f, 0.0f);
    rays.Clear();
    DrawCombatRadar(rays, rayPlayer, nullptr, nullptr, 1.0f);
    pass &= Check(FindRadarRay(rays, {0.20f, 0.85f, 1.0f, 0.58f}) < 0 &&
        FindRadarRay(rays, {1.0f, 0.55f, 0.12f, 0.58f}) >= 0,
        "Punch charging hides only that arm's Rocket path");
    rayPlayer.ResetCombatState();
    GameInput chargeLeftRocket{};
    chargeLeftRocket.leftMouseDown = true;
    rayPlayer.Update(1.0 / 60.0, chargeLeftRocket, 0.0f, 0.0f);
    rays.Clear();
    DrawCombatRadar(rays, rayPlayer, nullptr, nullptr, 1.0f);
    pass &= Check(FindRadarRay(rays, {0.20f, 0.85f, 1.0f, 0.58f}) >= 0,
        "Rocket charging retains that arm's predicted path");
    for (int tick = 0; tick < 40; ++tick)
        rayPlayer.Update(1.0 / 60.0, chargeLeftRocket, 0.0f, 0.0f);
    rayPlayer.Update(1.0 / 60.0, {}, 0.0f, 0.0f);
    rays.Clear();
    DrawCombatRadar(rays, rayPlayer, nullptr, nullptr, 1.0f);
    pass &= Check(rayPlayer.GetLeftArm().IsFistAway() &&
        FindRadarRay(rays, {0.20f, 0.85f, 1.0f, 0.58f}) < 0 &&
        FindRadarRay(rays, {1.0f, 0.55f, 0.12f, 0.58f}) >= 0,
        "A launched fist hides its own path while the other arm remains available");
    rayPlayer.ResetCombatState();
    rays.Clear();
    DrawCombatRadar(rays, rayPlayer, nullptr, nullptr, 1.0f);
    pass &= Check(FindRadarRay(rays, {0.20f, 0.85f, 1.0f, 0.58f}) >= 0,
        "Reset restores both Rocket paths");
    FlowScreenState radarFlow;
    ModelScene radarScene;
    CockpitPresentation radarCockpit;
    radarFlow.phase = FlowPhase::Tutorial;
    radarFlow.presentation = FlowPresentation::Normal;
    BuildFullGameUi(radarFlow, &radarTutorial, nullptr, radarPlayer, 0.0,
        radarCockpit, false, radarScene, radarList);
    pass &= Check(FindRectangle(radarList, 638.5f, 351.0f, 3, 18) >= 0,
        "The default cross and coverage guide shows the center reticle");
    BuildFullGameUi(radarFlow, &radarTutorial, nullptr, radarPlayer, 0.0,
        radarCockpit, false, radarScene, radarList, 0.0f, 1280, 720,
        nullptr, RadarDisplayMode::Both, nullptr, nullptr,
        AimGuideMode::Legacy);
    pass &= Check(FindRectangle(radarList, 638.5f, 351.0f, 3, 18) >= 0,
        "Legacy mode restores the fixed crosshair");
    pass &= Check(!HasRightRadar(radarList),
        "Radar waits for the tutorial lock-on HUD while the reticle stays visible");
    pass &= Check(CountRingSegments(radarList, 640.0f, 360.0f,
            60.0f, UiPlacement::Safe) == 0,
        "Direction ring waits for the same tutorial lock-on HUD");
    radarFlow.presentation = FlowPresentation::Opening;
    BuildFullGameUi(radarFlow, &radarTutorial, nullptr, radarPlayer, 0.0,
        radarCockpit, false, radarScene, radarList);
    pass &= Check(FindRectangle(radarList, 638.5f, 351.0f, 3, 18) < 0,
        "Opening curtain hides the HUD reticle");
    pass &= Check(CountRingSegments(radarList, 640.0f, 360.0f,
            60.0f, UiPlacement::Safe) == 0,
        "Opening curtain hides the direction ring");
    radarFlow.phase = FlowPhase::Title;
    radarFlow.presentation = FlowPresentation::Normal;
    BuildFullGameUi(radarFlow, nullptr, nullptr, radarPlayer, 0.0,
        radarCockpit, false, radarScene, radarList);
    pass &= Check(FindRectangle(radarList, 638.5f, 351.0f, 3, 18) < 0,
        "Title screen hides the HUD reticle");
    pass &= Check(CountRingSegments(radarList, 640.0f, 360.0f,
            60.0f, UiPlacement::Safe) == 0,
        "Title screen hides the direction ring");
    radarFlow.phase = FlowPhase::Day1;
    CombatSession readyRadar(BattlePreviewKind::Day1, radarPlayer);
    BuildFullGameUi(radarFlow, nullptr, &readyRadar, radarPlayer, 0.0,
        radarCockpit, false, radarScene, radarList);
    pass &= Check(HasRightRadar(radarList) &&
        FindRectangle(radarList, 638.5f, 351.0f, 3, 18) < 0,
        "Ready shows the lock-on radar while the center reticle keeps its timing");
    pass &= Check(CountRingSegments(radarList, 640.0f, 360.0f,
            60.0f, UiPlacement::Safe) == 48,
        "Ready shows the direction ring with the lock-on radar");
    readyRadar.Start();
    BuildFullGameUi(radarFlow, nullptr, &readyRadar, radarPlayer, 0.0,
        radarCockpit, false, radarScene, radarList);
    pass &= Check(readyRadar.GetPhase() == BattlePhase::Countdown &&
        HasRightRadar(radarList) &&
        FindRectangle(radarList, 638.5f, 351.0f, 3, 18) < 0,
        "Countdown keeps the lock-on radar but not the early reticle");
    pass &= Check(CountRingSegments(radarList, 640.0f, 360.0f,
            60.0f, UiPlacement::Safe) == 48,
        "Countdown keeps the direction ring");
    readyRadar.Start(true);
    BuildFullGameUi(radarFlow, nullptr, &readyRadar, radarPlayer, 0.0,
        radarCockpit, false, radarScene, radarList);
    pass &= Check(readyRadar.GetPhase() == BattlePhase::Playing &&
        HasRightRadar(radarList) &&
        FindRectangle(radarList, 638.5f, 351.0f, 3, 18) >= 0,
        "Playing shows radar and the default center reticle");
    pass &= Check(CountRingSegments(radarList, 640.0f, 360.0f,
            60.0f, UiPlacement::Safe) == 48,
        "Playing shows the direction ring around the reticle");
    radarCockpit.SetEmergency(true, 3.0f);
    BuildFullGameUi(radarFlow, nullptr, &readyRadar, radarPlayer, 0.0,
        radarCockpit, false, radarScene, radarList);
    pass &= Check(FindText(radarList, "BASE HP", CenteredTextX("BASE HP", 1.3f), 12, 1.3f) < 0 &&
        FindText(radarList, "F4: SKIP PHASE", 1040, 18) < 0 &&
        !HasRightRadar(radarList) &&
        CountRingSegments(radarList, 640.0f, 360.0f,
            60.0f, UiPlacement::Safe) == 0,
        "Emergency shutdown hides the entire gameplay HUD");
    radarCockpit.SetEmergency(false, 0.0f);
    BuildFullGameUi(radarFlow, nullptr, &readyRadar, radarPlayer, 0.0,
        radarCockpit, false, radarScene, radarList);
    pass &= Check(FindText(radarList, "BASE HP", CenteredTextX("BASE HP", 1.3f), 12, 1.3f) >= 0 &&
        HasRightRadar(radarList),
        "Completing the reboot restores the gameplay HUD");
    radarCockpit.Start(CockpitMode::FullStartup);
    radarCockpit.Update(1.9f);
    BuildFullGameUi(radarFlow, nullptr, &readyRadar, radarPlayer, 0.0,
        radarCockpit, false, radarScene, radarList);
    pass &= Check(!HasRightRadar(radarList),
        "Full startup delays radar until the target HUD check");
    pass &= Check(CountRingSegments(radarList, 640.0f, 360.0f,
            60.0f, UiPlacement::Safe) == 0,
        "Full startup delays the direction ring with the target HUD");
    radarCockpit.Update(0.4f);
    BuildFullGameUi(radarFlow, nullptr, &readyRadar, radarPlayer, 0.0,
        radarCockpit, false, radarScene, radarList);
    pass &= Check(HasRightRadar(radarList),
        "Full startup enables radar with the target HUD check");
    pass &= Check(CountRingSegments(radarList, 640.0f, 360.0f,
            60.0f, UiPlacement::Safe) == 48,
        "Full startup enables the direction ring with the target HUD");
    radarCockpit.Start(CockpitMode::QuickStartup);
    radarCockpit.Update(0.2f);
    BuildFullGameUi(radarFlow, nullptr, &readyRadar, radarPlayer, 0.0,
        radarCockpit, false, radarScene, radarList);
    const bool quickBeforeTarget = !HasRightRadar(radarList);
    radarCockpit.Update(0.2f);
    BuildFullGameUi(radarFlow, nullptr, &readyRadar, radarPlayer, 0.0,
        radarCockpit, false, radarScene, radarList);
    pass &= Check(quickBeforeTarget && HasRightRadar(radarList),
        "Quick startup activates radar with its target HUD check");
    pass &= Check(CountRingSegments(radarList, 640.0f, 360.0f,
            60.0f, UiPlacement::Safe) == 48,
        "Quick startup activates the direction ring with its target HUD check");
    radarCockpit.Start(CockpitMode::BossStartup);
    BuildFullGameUi(radarFlow, nullptr, &readyRadar, radarPlayer, 0.0,
        radarCockpit, false, radarScene, radarList);
    pass &= Check(HasRightRadar(radarList),
        "Boss startup activates radar with its first target HUD check");
    pass &= Check(CountRingSegments(radarList, 640.0f, 360.0f,
            60.0f, UiPlacement::Safe) == 48,
        "Boss startup activates the direction ring with its target HUD check");
    radarCockpit.Reset();
    for (int hit = 0; hit < 20 &&
            !radarPlayer.GetVitality().IsDefeated(); ++hit)
        radarPlayer.ReceivePlayerHit(PlayerHitType::NeedleFinisher);
    readyRadar.Update(1.0f / 60.0f, {}, 0.0f, 0.0f);
    BuildFullGameUi(radarFlow, nullptr, &readyRadar, radarPlayer, 0.0,
        radarCockpit, false, radarScene, radarList);
    pass &= Check(readyRadar.GetPhase() == BattlePhase::GameOver &&
        !HasRightRadar(radarList) &&
        FindRectangle(radarList, 638.5f, 351.0f, 3, 18) < 0,
        "Game Over hides radar and reticle");
    pass &= Check(CountRingSegments(radarList, 640.0f, 360.0f,
            60.0f, UiPlacement::Safe) == 0,
        "Game Over hides the direction ring");
    FirstPersonGame clearPlayer(GameConfig{}, {0.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession clearRadar(BattlePreviewKind::MissileUnit, clearPlayer);
    clearRadar.Start(true);
    for (int tick = 0; tick < 1000 &&
            clearRadar.GetPhase() == BattlePhase::Playing; ++tick) {
        clearRadar.Update(1.0f / 60.0f, {}, 0.0f, 0.0f);
        for (const BattleEnemy& enemy : clearRadar.GetEnemies())
            if (!enemy.defeated) clearRadar.ApplyTargetDamage(enemy.id, 1);
    }
    BuildFullGameUi(radarFlow, nullptr, &clearRadar, clearPlayer, 0.0,
        radarCockpit, false, radarScene, radarList);
    pass &= Check(clearRadar.GetPhase() == BattlePhase::Clear &&
        !HasRightRadar(radarList),
        "Clear hides the target HUD radar");
    pass &= Check(CountRingSegments(radarList, 640.0f, 360.0f,
            60.0f, UiPlacement::Safe) == 0,
        "Clear hides the direction ring");
    FirstPersonGame player(GameConfig{}, {0.0f, 2.0f, -3.0f},
        Vector3{0.0f, 2.0f, 10.0f});
    ModelScene scene;
    UiDrawList list;
    FlowScreenState flow;
    CockpitPresentation cockpit;

    UiDrawList glyphs;
    glyphs.Text("A~", 10.0f, 20.0f, 1.25f);
    const auto& fontCommands = glyphs.GetCommands();
    pass &= Check(fontCommands.size() == 2 &&
        fontCommands[0].image == "debugfont.png" &&
        Near(fontCommands[0].width, 11.25f) &&
        Near(fontCommands[1].x, 21.25f) &&
        Near(fontCommands[0].u, 5.0f * 9.0f / 128.0f) &&
        Near(fontCommands[1].u, 10.0f * 9.0f / 128.0f) &&
        Near(fontCommands[1].v, 6.0f * 18.0f / 128.0f),
        "Font commands retain the original atlas cells and character advance");
    glyphs.Clear();
    glyphs.SetTextShadowEnabled(true);
    glyphs.Text("A~", 10.0f, 20.0f, 1.25f, {0.6f, 0.8f, 1.0f, 0.5f});
    const auto& shadowGlyphs = glyphs.GetCommands();
    pass &= Check(shadowGlyphs.size() == 4 &&
        Near(shadowGlyphs[0].x, 11.0f) &&
        Near(shadowGlyphs[0].y, 21.0f) &&
        Near(shadowGlyphs[0].color.a, 0.39f) &&
        Near(shadowGlyphs[2].x, 10.0f) &&
        Near(shadowGlyphs[2].y, 20.0f) &&
        Near(shadowGlyphs[2].color.a, 0.5f) &&
        Near(shadowGlyphs[0].u, shadowGlyphs[2].u),
        "HUD shadow precedes original-color glyphs without changing font UVs");
    glyphs.Clear();
    glyphs.Text("A", 10.0f, 20.0f);
    pass &= Check(glyphs.GetCommands().size() == 1,
        "Clearing a draw list resets the optional text shadow");
    glyphs.Clear();
    glyphs.SetTextShadowEnabled(true);
    glyphs.Text("08R", 10.0f, 20.0f, 1.3f, {1.0f, 1.0f, 1.0f, 0.5f},
        UiTextStyle::OutlinedBold);
    const auto& outlinedGlyphs = glyphs.GetCommands();
    pass &= Check(outlinedGlyphs.size() == 3 &&
        outlinedGlyphs[0].textStyle == UiTextStyle::OutlinedBold &&
        Near(outlinedGlyphs[0].color.a, 0.5f) &&
        Near(outlinedGlyphs[1].x - outlinedGlyphs[0].x, 11.7f),
        "Outlined glyphs retain opacity and advance and replace the shadow pass");

    BuildFullGameUi(flow, nullptr, nullptr, player, 0.25, cockpit,
        false, scene, list);
    pass &= Check(list.GetCommands().size() >= 2 &&
        list.GetCommands()[0].image == "title.png" &&
        list.GetCommands()[0].placement == UiPlacement::Cover &&
        list.GetCommands()[1].image == "startbar.png" &&
        list.GetCommands()[1].placement == UiPlacement::Safe,
        "Title art fills the viewport while the prompt stays in the safe area");
    for (const auto [width, height] : {
            std::pair{1280.0f, 720.0f}, std::pair{1920.0f, 1200.0f},
            std::pair{2560.0f, 1080.0f}}) {
        const UiLayout layout(width, height);
        const UiBounds title = layout.Map(list.GetCommands()[0]);
        const UiBounds prompt = layout.Map(list.GetCommands()[1]);
        pass &= Check(title.left <= 0.001f && title.top <= 0.001f &&
            title.left + title.width >= width - 0.001f &&
            title.top + title.height >= height - 0.001f &&
            prompt.left >= 0.0f && prompt.left + prompt.width <= width,
            "Title covers 16:9, 16:10 and ultrawide without clipping the prompt");
    }
    BuildFullGameUi(flow, nullptr, nullptr, player, 0.75, cockpit,
        false, scene, list);
    pass &= Check(list.GetCommands().size() == 1 &&
        list.GetCommands()[0].image == "title.png", "Title blink off");

    StoryPage page{"Story1", "story1.png", 825.0f, 904.0f,
        7, 380.0f, 133.0f, false, true};
    flow.phase = FlowPhase::Story1;
    flow.presentation = FlowPresentation::Story;
    flow.page = &page;
    flow.showPrompt = true;
    BuildFullGameUi(flow, nullptr, nullptr, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(list.GetCommands()[0].placement == UiPlacement::FullViewport &&
        Near(UiLayout(2560.0f, 1080.0f).Map(list.GetCommands()[0]).width,
            2560.0f), "Story background fills the whole ultrawide viewport");
    pass &= Check(FindText(list, "SPACE / ENTER / A: NEXT", 1059, 650) >= 0 &&
        FindText(list, "K / START: SKIP", 1095, 682) >= 0 &&
        FindText(list, "K / START: SKIP", 1096, 683) < 0 &&
        1059.0f + 23.0f * 9.0f <= 1280.0f,
        "Story prompts stay unshadowed and inside the design width");
    const int storyPrompt = FindText(list, "SPACE / ENTER / A: NEXT",
        1059, 650);
    pass &= Check(storyPrompt >= 0 &&
        list.GetCommands()[storyPrompt].placement == UiPlacement::RightEdge,
        "Story prompt follows the output right edge without stretching glyphs");
    flow.phase = FlowPhase::Prologue;
    BuildFullGameUi(flow, nullptr, nullptr, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(FindText(list, "SPACE / ENTER / A: FAST FORWARD",
        987, 650) >= 0 && 987.0f + 31.0f * 9.0f <= 1280.0f,
        "Prologue fast-forward prompt remains inside the design width");
    flow.phase = FlowPhase::Ending;
    flow.presentation = FlowPresentation::EndingHold;
    BuildFullGameUi(flow, nullptr, nullptr, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(FindText(list, "MISSION COMPLETE", 500, 650, 1.3f) >= 0 &&
        FindText(list, "MISSION COMPLETE", 501, 651, 1.3f) < 0 &&
        FindText(list, "ENTER / A / K / START: RETURN TO TITLE",
            380, 682) >= 0,
        "Ending hold keeps the original return prompt");

    flow = {};
    flow.phase = FlowPhase::Tutorial;
    TutorialSession tutorial;
    tutorial.Start({});
    cockpit.Start(CockpitMode::FullStartup);
    cockpit.Update(1.35f);
    BuildFullGameUi(flow, &tutorial, nullptr, player, 0.0, cockpit,
        false, scene, list);
    const int overlay = FindRectangle(list, 0, 0, 1280, 720, 0.75f);
    const int base = FindText(list, "BASE HP", CenteredTextX("BASE HP", 1.3f), 12, 1.3f);
    pass &= Check(overlay >= 0 && base > overlay,
        "Startup blackout is drawn before the enabled HUD");
    pass &= Check(base >= 0 &&
        list.GetCommands()[base].textStyle == UiTextStyle::OutlinedBold &&
        FindText(list, "BASE HP", CenteredTextX("BASE HP", 1.3f) + 1, 13, 1.3f) < 0 &&
        FindText(list, cockpit.GetTitle(), 461, 153, 1.2f) >= 0,
        "Startup checks use a shadow while the Base HUD uses an outline");
    pass &= Check(list.GetCommands()[overlay].placement ==
        UiPlacement::FullViewport,
        "Cockpit blackout covers the entire output viewport");
    pass &= Check(FindText(list, "ARMOR", 44, 628, 1.3f) < 0,
        "Tutorial HUD visibility overrides startup line count");
    pass &= Check(FindText(list, "K / START: SKIP TUTORIAL", 1020, 690, 1.0f) < 0,
        "Tutorial skip prompt stays hidden during startup");

    constexpr CockpitMode startupModes[]{CockpitMode::FullStartup,
        CockpitMode::QuickStartup, CockpitMode::BossStartup};
    for (CockpitMode mode : startupModes) {
        cockpit.Start(mode);
        cockpit.Update(mode == CockpitMode::FullStartup ? 3.1f : 1.0f);
        BuildFullGameUi(flow, &tutorial, nullptr, player, 0.0, cockpit,
            false, scene, list);
        pass &= Check(FindText(list, "SYSTEM ALL GREEN", 470, 465, 1.8f) >= 0 &&
            FindText(list, "START UP", 550, 365.0f, 2.5f) < 0 &&
            FindText(list, "SUPER ROBOT BEAST G",
                CenteredTextX("SUPER ROBOT BEAST G", 1.4f), 310.0f, 1.4f) < 0,
            "All-green text precedes the startup final cue");
        cockpit.Update(mode == CockpitMode::FullStartup ? 0.71f : 0.31f);
        BuildFullGameUi(flow, &tutorial, nullptr, player, 0.0, cockpit,
            false, scene, list);
        pass &= Check(FindText(list, "START UP", 550, 365.0f, 2.5f) >= 0 &&
            FindText(list, "SUPER ROBOT BEAST G",
                CenteredTextX("SUPER ROBOT BEAST G", 1.4f), 310.0f, 1.4f) >= 0 &&
            FindText(list, cockpit.GetTitle(), 460, 152, 1.2f) < 0 &&
            FindText(list, "SYSTEM ALL GREEN", 470, 465, 1.8f) < 0 &&
            FindText(list, cockpit.GetLine(0), 430, 220) < 0,
            "Final startup cue replaces checks in all startup modes");
    }

    cockpit.Reset();
    BuildFullGameUi(flow, &tutorial, nullptr, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(FindRectangle(list, 348, 100, 560, 122, 0.72f) >= 0,
        "Tutorial panel uses original dimensions");
    pass &= Check(FindText(list, "K / START: SKIP TUTORIAL", 1020, 690, 1.0f) >= 0 &&
        1020.0f + 24.0f * 9.0f <= 1280.0f,
        "Tutorial skip prompt remains on screen");
    pass &= Check(FindRectangle(list, 31, 579, 326, 116) < 0 &&
        FindRectangle(list, 486, 8, 320, 92) < 0,
        "Gameplay HUD has no extra panel backgrounds");
    BuildFullGameUi(flow, &tutorial, nullptr, player, 0.0, cockpit,
        true, scene, list);
    pass &= Check(FindText(list, "Combat Prototype v0.4", 16, 16) >= 0 &&
        FindText(list, "SESSION: TUTORIAL", 760, 16) >= 0 &&
        FindText(list, "Camera: First Person | Control: Driving | V/R3",
            16, 352) >= 0,
        "Tutorial data is available before a practice combat session exists");

    tutorial.SkipToFreePractice();
    BuildFullGameUi(flow, &tutorial, nullptr, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(FindText(list, "SYSTEM ALL GREEN", 360, 168) >= 0 &&
        FindText(list, "FREE PRACTICE - ALL FUNCTIONS UNLOCKED", 360, 190) >= 0 &&
        FindText(list, "ENTER / START: CONTINUE", 1020, 690, 1.0f) >= 0 &&
        1020.0f + 23.0f * 9.0f <= 1280.0f,
        "Free-practice prompt remains on screen");
    CombatSession practice(BattlePreviewKind::Practice, player);
    BuildFullGameUi(flow, &tutorial, &practice, player, 0.0, cockpit,
        true, scene, list);
    pass &= Check(FindText(list, "Combat Prototype v0.4", 16, 16) >= 0 &&
        FindText(list, "SESSION: TUTORIAL", 760, 16) >= 0 &&
        FindRectangle(list, 6, 7, 468, 128) < 0,
        "Practice data follows original layout without an extra panel");
    flow.phase = FlowPhase::Day1;
    BuildFullGameUi(flow, nullptr, &practice, player, 0.0, cockpit,
        true, scene, list);
    pass &= Check(FindText(list, "SESSION: DAY1", 760, 16) >= 0 &&
        FindText(list, "Ready Debug: 0 Boss", 16, 82) < 0,
        "Formal battle shows F3 data without practice spawn instructions");
    flow.phase = FlowPhase::Tutorial;

    GameInput spawnBoss;
    spawnBoss.practiceCommand = PracticeCommand::BossSpawn;
    practice.Update(1.0f / 60.0f, spawnBoss, 0.0f, 0.0f);
    const BattleBoss* practiceBoss = practice.GetBoss();
    pass &= Check(practiceBoss != nullptr, "Practice Boss command spawns a Boss");
    if (practiceBoss) {
        char bossLabel[64]{};
        std::snprintf(bossLabel, sizeof(bossLabel), "BOSS CORE %02d / %02d",
            practiceBoss->GetHitPoints(), practiceBoss->GetMaximumHitPoints());
        BuildFullGameUi(flow, &tutorial, &practice, player, 0.0, cockpit,
            false, scene, list);
        pass &= Check(FindText(list, bossLabel, 520, 96, 1.1f) >= 0,
            "Practice Boss HP appears with F3 data hidden");
        BuildFullGameUi(flow, &tutorial, &practice, player, 0.0, cockpit,
            true, scene, list);
        pass &= Check(FindText(list, bossLabel, 520, 96, 1.1f) < 0,
            "Practice F3 data replaces the regular Boss HP label");
        pass &= Check(FindText(list, "SESSION: TUTORIAL", 760, 16) >= 0 &&
            FindText(list, "SESSION: TUTORIAL", 761, 17) >= 0,
            "F3 data text uses the shared HUD shadow");
    }

    TutorialSession steps;
    TutorialObservation observation;
    steps.Start(observation);
    WaitTutorial(steps, observation);
    observation.cameraYaw = 1.6f;
    GameInput connect;
    connect.switchView.pressed = true;
    steps.Update(1.0f / 60.0f, connect, observation);
    WaitTutorial(steps, observation);
    BuildFullGameUi(flow, &steps, nullptr, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(steps.GetStep() == TutorialStep::Mobility &&
        FindText(list, "COCKPIT MOBILITY CONTROL TEST", 360, 140, 1.25f) >= 0 &&
        FindText(list, "ARMOR", 44, 628, 1.3f) >= 0,
        "Mobility step connects the cockpit and enables armor");
    const int armorText = FindText(list, "ARMOR", 44, 628, 1.3f);
    pass &= Check(armorText >= 0 &&
        list.GetCommands()[armorText].placement == UiPlacement::LeftEdge &&
        Near(UiLayout(2560.0f, 1080.0f).Map(
            list.GetCommands()[armorText]).left, 66.0f),
        "Armor HUD follows the actual left edge on ultrawide screens");

    observation.cameraYaw = 2.2f;
    observation.playerPosition.z = 5.1f;
    steps.Update(1.0f / 60.0f, {}, observation);
    WaitTutorial(steps, observation);
    BuildFullGameUi(flow, &steps, nullptr, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(steps.GetStep() == TutorialStep::Punch &&
        FindText(list, "SHIFT + LMB / RMB: PUNCH   L WAIT   R WAIT",
            360, 168) >= 0 &&
        FindText(list, "GAMEPAD LT / RT: PUNCH", 360, 190) >= 0 &&
        FindText(list, "L ARM", 450, 570, 1.3f) >= 0 &&
        !HasRightRadar(list) &&
        CountRingSegments(list, 640.0f, 360.0f,
            60.0f, UiPlacement::Safe) == 0,
        "Punch step enables both arm indicators and shared progress");
    observation.leftPunchHit = true;
    steps.Update(1.0f / 60.0f, {}, observation);
    BuildFullGameUi(flow, &steps, nullptr, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(FindText(list,
        "SHIFT + LMB / RMB: PUNCH   L PASS   R WAIT", 360, 168) >= 0,
        "Punch progress reports each arm independently");
    observation.rightPunchHit = true;
    steps.Update(1.0f / 60.0f, {}, observation);
    observation.leftPunchHit = observation.rightPunchHit = false;
    WaitTutorial(steps, observation);
    BuildFullGameUi(flow, &steps, nullptr, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(steps.GetStep() == TutorialStep::RocketPunch &&
        FindText(list, "LMB / RMB: ROCKET PUNCH   L WAIT   R WAIT",
            360, 168) >= 0 &&
        FindText(list, "GAMEPAD LB / RB: ROCKET PUNCH", 360, 190) >= 0 &&
        FindText(list, "LMB / RMB: ROCKET PUNCH   L WAIT   R WAIT",
            361, 169) >= 0 &&
        HasRightRadar(list) &&
        CountRingSegments(list, 640.0f, 360.0f,
            60.0f, UiPlacement::Safe) == 48,
        "Rocket Punch step activates the lock-on radar and shadowed instruction");

    observation.leftRocketHit = observation.rightRocketHit = true;
    steps.Update(1.0f / 60.0f, {}, observation);
    observation.leftRocketHit = observation.rightRocketHit = false;
    WaitTutorial(steps, observation);
    BuildFullGameUi(flow, &steps, nullptr, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(steps.GetStep() == TutorialStep::Defense &&
        FindText(list, "HOLD POSITION. WATCH THE SHIELD ABSORB THE HIT.",
            360, 168) >= 0 &&
        FindText(list, "SHIELD", 44, 588, 1.3f) >= 0,
        "Defense step enables shield information");
    const RocketPreviewTrajectory lockPath =
        player.GetLeftArm().GetRocketPreviewTrajectory(
            player.GetPlayer().GetPosition(),
            player.GetPlayer().GetBodyYaw());
    const Vector3 lockPosition{
        lockPath.start.x + lockPath.direction.x * 9.0f,
        lockPath.start.y + lockPath.direction.y * 9.0f,
        lockPath.start.z + lockPath.direction.z * 9.0f};
    scene.cameraPosition = {0.0f, 5.85f, 0.0f};
    scene.cameraTarget = {0.0f, 5.85f, 15.0f};
    player.SpawnTarget({"target_tutorial_hidden", lockPosition,
        1, {}, false, 1.25f});
    BuildFullGameUi(flow, &steps, nullptr, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(CountLockBars(list, 0.20f) == 0,
        "Defense does not lock onto hidden tutorial targets");
    player.RemoveTarget("target_tutorial_hidden");
    player.SpawnTarget({"target_tutorial_missile", lockPosition,
        1, {}, false, 0.45f, 1.0f, TargetDisplayKind::Projectile});
    BuildFullGameUi(flow, &steps, nullptr, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(CountLockBars(list, 0.20f) > 0,
        "Defense locks onto the visible training projectile");
    BuildFullGameUi(flow, &steps, nullptr, player, 0.0, cockpit,
        false, scene, list, 0.0f, 1920, 1200);
    pass &= Check(CountLockBars(list, 0.20f) > 0,
        "Training projectile lock remains projected at 16:10");
    player.RemoveTarget("target_tutorial_missile");
    observation.shieldAbsorbed = true;
    steps.Update(1.0f / 60.0f, {}, observation);
    observation.shieldAbsorbed = false;
    WaitTutorial(steps, observation);
    BuildFullGameUi(flow, &steps, nullptr, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(steps.GetStep() == TutorialStep::Dodge &&
        FindText(list, "PRESS [SPACE] / [A] TO PERFORM A DASH",
            360, 168) >= 0 &&
        FindText(list, "DODGE", 610, 610, 1.3f) >= 0,
        "Dodge step enables the dodge indicator");

    flow.phase = FlowPhase::Day1;
    BuildFullGameUi(flow, nullptr, nullptr, player, 0.0, cockpit,
        false, scene, list, 0.4f);
    pass &= Check(FindRectangle(list, 0, 0, 1280, 720, 0.4f) >= 0,
        "HP damage draws the original red overlay");
    BuildFullGameUi(flow, nullptr, nullptr, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(FindText(list, "SHIELD", 44, 588, 1.3f) >= 0 &&
        FindRectangle(list, 164, 634, 13, 10, 0.95f) >= 0,
        "Shield and armor use original coordinates");
    player.ReceivePlayerHit(PlayerHitType::Projectile);
    BuildFullGameUi(flow, nullptr, nullptr, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(FindRectangle(list, 210, 593, 34, 10, 0.80f) >= 0,
        "Empty shield segments use the original tint and spacing");
    CombatSession day1(BattlePreviewKind::Day1, player);
    BuildFullGameUi(flow, nullptr, &day1, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(FindText(list, "BASE HP", CenteredTextX("BASE HP", 1.3f), 12, 1.3f) >= 0 &&
        FindText(list, "15 / 15", CenteredTextX("15 / 15"), 38, 1.2f) >= 0 &&
        DefenseCellIs(list, 0, {0.42f, 1.0f, 0.62f, 0.95f}) &&
        DefenseCellIs(list, 13, {0.42f, 1.0f, 0.62f, 0.95f}) &&
        DefenseCellIs(list, 14, {0.42f, 1.0f, 0.62f, 0.95f}),
        "Day1 shows actual shield plus Base HP in one bar");
    CombatSession day2(BattlePreviewKind::Day2, player);
    BuildFullGameUi(flow, nullptr, &day2, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(FindText(list, "15 / 15", CenteredTextX("15 / 15"), 38, 1.2f) >= 0,
        "Day2 uses the shared 14-point generator plus one Base point");
    CombatSession boss(BattlePreviewKind::Boss, player);
    BuildFullGameUi(flow, nullptr, &boss, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(FindText(list, "15 / 15", CenteredTextX("15 / 15"), 38, 1.2f) >= 0,
        "Boss battle uses the shared defense bar");
    BattleCombatConfig tutorialConfig{};
    tutorialConfig.enemy.generatorHitPoints = 7;
    TutorialEncounter configuredTutorial(tutorialConfig);
    BuildFullGameUi(flow, &tutorial, nullptr, player, 0.0, cockpit,
        false, scene, list, 0.0f, 1280, 720, &configuredTutorial);
    pass &= Check(FindText(list, "8 / 8", CenteredTextX("8 / 8"), 38, 1.2f) >= 0,
        "Tutorial reads its loaded shield capacity rather than fixed HUD data");

    FirstPersonGame defensePlayer(GameConfig{}, {20.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession defense(BattlePreviewKind::Practice, defensePlayer);
    bool checkedPartial = false;
    for (int tick = 0; tick < 3900 &&
            defense.GetDefenseState() == DefenseState::ShieldActive; ++tick) {
        GameInput input{};
        if (tick % 500 == 0)
            input.practiceCommand = PracticeCommand::MissileLine;
        defense.Update(1.0f / 60.0f, input, 0.0f, 0.0f);
        if (!checkedPartial && defense.GetGeneratorHitPoints() < 14 &&
                defense.GetGeneratorHitPoints() > 0) {
            BuildFullGameUi(flow, nullptr, &defense, defensePlayer,
                0.0, cockpit, false, scene, list);
            char expected[24]{};
            std::snprintf(expected, sizeof(expected), "%d / 15",
                defense.GetGeneratorHitPoints() + 1);
            checkedPartial = FindText(list, expected, CenteredTextX(expected), 38, 1.2f) >= 0 &&
                DefenseCellIs(list, 0, {0.42f, 1.0f, 0.62f, 0.95f});
        }
    }
    BuildFullGameUi(flow, nullptr, &defense, defensePlayer,
        0.0, cockpit, false, scene, list);
    const int centerWarning = FindText(list, "SHIELD FAILURE",
        CenteredTextX("SHIELD FAILURE", 1.8f), 190, 1.8f);
    const int warningPanel = FindRectangle(list, 493, 176, 294, 94, 0.45f);
    const int topPanel = FindRectangle(list, 580, 59, 120, 21, 0.55f);
    const int topWarning = FindText(list, "BASE EXPOSED",
        CenteredTextX("BASE EXPOSED", 1.0f), 61, 1.0f);
    const int baseCell = FindRectangle(list, 499, 68, 16, 10);
    const auto alertIsCenteredAt = [&](float width, float height) {
        if (topWarning < 0) return false;
        const UiLayout layout(width, height);
        const UiBounds firstLetter = layout.Map(list.GetCommands()[topWarning]);
        constexpr float labelWidth = 12.0f * 9.0f;
        return Near(firstLetter.left + labelWidth * layout.safeScale * 0.5f,
            width * 0.5f);
    };
    bool onlyCoreIsRed = defense.GetDefenseState() == DefenseState::ShieldFading &&
        defense.GetBaseHitPoints() == 1 && checkedPartial &&
        FindText(list, "BASE HP", CenteredTextX("BASE HP", 1.3f), 12, 1.3f) >= 0 &&
        FindText(list, "1 / 15", CenteredTextX("1 / 15"), 38, 1.2f) >= 0 &&
        topPanel > baseCell && topWarning > topPanel &&
        alertIsCenteredAt(1280.0f, 720.0f) &&
        alertIsCenteredAt(1600.0f, 900.0f) &&
        alertIsCenteredAt(2560.0f, 1080.0f) &&
        warningPanel >= 0 && centerWarning > warningPanel &&
        list.GetCommands()[centerWarning].textStyle == UiTextStyle::Warning &&
        list.GetCommands()[topWarning].textStyle == UiTextStyle::Outlined &&
        Near(list.GetCommands()[centerWarning].color.r, 1.0f) &&
        Near(list.GetCommands()[centerWarning].color.g, 0.20f) &&
        FindText(list, "BASE EXPOSED",
            CenteredTextX("BASE EXPOSED", 1.8f), 226, 1.8f) >= 0 &&
        DefenseCellIs(list, 14, {0.12f, 0.32f, 0.19f, 0.75f}) &&
        DefenseCellIs(list, 0, {1.0f, 0.20f, 0.16f, 0.98f});
    pass &= Check(onlyCoreIsRed,
        "Broken shield retains one red Base cell through the protected fade");
    BuildFullGameUi(flow, nullptr, &defense, defensePlayer,
        0.8, cockpit, false, scene, list);
    pass &= Check(FindRectangle(list, 580, 59, 120, 21, 0.55f) < 0 &&
        FindText(list, "BASE EXPOSED",
            CenteredTextX("BASE EXPOSED", 1.0f), 61, 1.0f) < 0 &&
        FindText(list, "SHIELD FAILURE",
            CenteredTextX("SHIELD FAILURE", 1.8f), 190, 1.8f) >= 0,
        "Top Base warning blinks without hiding the central failure message");
    BattleCombatConfig day2DefenseConfig{};
    day2DefenseConfig.enemy.generatorHitPoints = 20;
    FirstPersonGame day2DefensePlayer(GameConfig{}, {20.0f, 5.85f, 0.0f},
        std::vector<FirstPersonTarget>{});
    CombatSession day2Defense(BattlePreviewKind::Practice,
        day2DefensePlayer, {}, day2DefenseConfig);
    for (int tick = 0; tick < 3900 &&
            day2Defense.GetGeneratorHitPoints() > 0; ++tick) {
        GameInput input{};
        if (tick % 500 == 0)
            input.practiceCommand = PracticeCommand::MissileLine;
        day2Defense.Update(1.0f / 60.0f, input, 0.0f, 0.0f);
    }
    BuildFullGameUi(flow, nullptr, &day2Defense, day2DefensePlayer,
        0.0, cockpit, false, scene, list);
    pass &= Check(day2Defense.GetGeneratorHitPoints() == 0 &&
        day2Defense.GetBaseHitPoints() == 1 &&
        FindText(list, "1 / 21", CenteredTextX("1 / 21"), 38, 1.2f) >= 0 &&
        DefenseCellIs(list, 0, {1.0f, 0.20f, 0.16f, 0.98f}),
        "Day2 shield loss leaves one actual Base HP in the red last cell");
    for (int tick = 0; tick < 80 &&
            defense.GetDefenseState() != DefenseState::BaseExposed; ++tick)
        defense.Update(1.0f / 60.0f, {}, 0.0f, 0.0f);
    BuildFullGameUi(flow, nullptr, &defense, defensePlayer,
        0.0, cockpit, false, scene, list);
    pass &= Check(defense.GetDefenseState() == DefenseState::BaseExposed &&
        FindText(list, "BASE EXPOSED",
            CenteredTextX("BASE EXPOSED", 1.0f), 61, 1.0f) >= 0 &&
        FindText(list, "SHIELD FAILURE",
            CenteredTextX("SHIELD FAILURE", 1.8f), 190, 1.8f) >= 0 &&
        DefenseCellIs(list, 0, {1.0f, 0.20f, 0.16f, 0.98f}),
        "Exposed Base keeps the red last cell after fade completion");
    for (int tick = 0; tick < 80; ++tick)
        defense.Update(1.0f / 60.0f, {}, 0.0f, 0.0f);
    BuildFullGameUi(flow, nullptr, &defense, defensePlayer,
        0.0, cockpit, false, scene, list);
    pass &= Check(defense.GetDefenseWarningRemaining() == 0.0f &&
        FindText(list, "SHIELD FAILURE",
            CenteredTextX("SHIELD FAILURE", 1.8f), 190, 1.8f) < 0 &&
        FindText(list, "BASE EXPOSED",
            CenteredTextX("BASE EXPOSED", 1.0f), 61, 1.0f) >= 0,
        "Central warning expires while the exposed-Base HUD alert persists");
    for (int tick = 0; tick < 1200 && defense.GetBaseHitPoints() > 0; ++tick) {
        GameInput input{};
        if (tick == 0) input.practiceCommand = PracticeCommand::SingleMissile;
        defense.Update(1.0f / 60.0f, input, 0.0f, 0.0f);
    }
    BuildFullGameUi(flow, nullptr, &defense, defensePlayer,
        0.0, cockpit, false, scene, list);
    pass &= Check(defense.GetBaseHitPoints() == 0 &&
        FindText(list, "0 / 15", CenteredTextX("0 / 15"), 38, 1.2f) >= 0 &&
        FindText(list, "SHIELD FAILURE",
            CenteredTextX("SHIELD FAILURE", 1.8f), 190, 1.8f) < 0 &&
        DefenseCellIs(list, 0, {0.12f, 0.32f, 0.19f, 0.75f}),
        "Destroyed Base shows zero actual HP and an empty final cell");
    GameInput resetDefense{};
    resetDefense.resetTarget.pressed = true;
    defense.Update(1.0f / 60.0f, resetDefense, 0.0f, 0.0f);
    BuildFullGameUi(flow, nullptr, &defense, defensePlayer,
        0.0, cockpit, false, scene, list);
    pass &= Check(FindText(list, "15 / 15", CenteredTextX("15 / 15"), 38, 1.2f) >= 0 &&
        FindText(list, "BASE EXPOSED",
            CenteredTextX("BASE EXPOSED", 1.0f), 61, 1.0f) < 0 &&
        DefenseCellIs(list, 0, {0.42f, 1.0f, 0.62f, 0.95f}),
        "Practice reset restores the combined Base HP bar");
    BuildFullGameUi(flow, nullptr, &day1, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(FindText(list, "READY - PRESS ENTER / GAMEPAD START TO START",
        405, 300, 1.5f) >= 0,
        "Ready prompt appears before battle starts");
    cockpit.Start(CockpitMode::FullStartup);
    BuildFullGameUi(flow, nullptr, &day1, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(FindText(list, "BASE HP", CenteredTextX("BASE HP", 1.3f), 12, 1.3f) >= 0 &&
        FindText(list, "ARMOR", 44, 628, 1.3f) < 0 &&
        FindText(list, "READY - PRESS ENTER / GAMEPAD START TO START",
            405, 300, 1.5f) < 0,
        "Battle startup stages HUD and hides Ready text");
    cockpit.Reset();
    cockpit.SetEmergency(true, 3.0f);
    BuildFullGameUi(flow, nullptr, &day1, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(FindText(list, "WARNING", 560, 260, 1.8f) >= 0 &&
        FindText(list, "BASE HP", CenteredTextX("BASE HP", 1.3f), 12, 1.3f) < 0,
        "Emergency shutdown covers the battle HUD");
    cockpit.SetEmergency(true, 0.5f);
    BuildFullGameUi(flow, nullptr, &day1, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(FindText(list, "REBOOTING...", 525, 230, 1.6f) >= 0 &&
        FindText(list, "SYSTEM ALL GREEN", 470, 465, 1.8f) >= 0,
        "Emergency reboot uses the original cue text");
    cockpit.Reset();
    flow.presentation = FlowPresentation::Closing;
    flow.curtainAmount = 0.5f;
    BuildFullGameUi(flow, nullptr, &day1, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(FindRectangle(list, 0, -360, 1280, 720) >= 0 &&
        FindText(list, "BASE HP", CenteredTextX("BASE HP", 1.3f), 12, 1.3f) < 0,
        "Cinematic curtain suppresses battle HUD");
    cockpit.Start(CockpitMode::FullStartup);
    constexpr FlowPhase startupPhases[]{FlowPhase::Tutorial, FlowPhase::Day1,
        FlowPhase::Day2, FlowPhase::Boss};
    for (const FlowPhase phase : startupPhases) {
        flow.phase = phase;
        flow.presentation = FlowPresentation::Opening;
        BuildFullGameUi(flow, nullptr, &day1, player, 0.0, cockpit,
            false, scene, list);
        const int startupOverlay = FindRectangle(list, 0, 0, 1280, 720,
            cockpit.GetOverlayAlpha());
        const int openingCurtain = FindRectangle(list, 0, -360, 1280, 720);
        pass &= Check(startupOverlay >= 0 && openingCurtain > startupOverlay &&
            list.GetCommands()[startupOverlay].placement ==
                UiPlacement::FullViewport &&
            FindText(list, "COCKPIT INITIALIZATION", 460, 152, 1.2f) < 0,
            "Opening curtain reveals the startup overlay before checks begin");
    }
    flow.presentation = FlowPresentation::Normal;
    BuildFullGameUi(flow, nullptr, &day1, player, 0.0, cockpit,
        false, scene, list);
    pass &= Check(FindRectangle(list, 0, 0, 1280, 720,
            cockpit.GetOverlayAlpha()) >= 0,
        "Startup overlay keeps the same opacity after the curtain opens");
    cockpit.Reset();

    PlayerCombatConfig quickDodge{};
    quickDodge.dodgeCooldown = 0.0f;
    FirstPersonGame dodging(GameConfig{}, {0.0f, 2.0f, -3.0f},
        Vector3{0.0f, 2.0f, 10.0f}, quickDodge);
    GameInput dodge;
    dodge.dodge.pressed = true;
    dodging.Update(1.0 / 60.0, dodge, 0.0f, 0.0f);
    pass &= Check(dodging.GetPlayer().GetDodgeCooldownRemaining() <= 0.0f &&
        !dodging.GetPlayer().IsDodgeReady(),
        "Dodge state can remain unavailable after cooldown reaches zero");
    BuildFullGameUi(flow, nullptr, nullptr, dodging, 0.0, cockpit,
        false, scene, list);
    pass &= Check(FindText(list, "RECHARGING", 610, 638, 1.3f) >= 0,
        "Dodge HUD follows the state, not the timer alone");

    ModelScene targetScene;
    targetScene.cameraPosition = {0.0f, 0.7f, -3.0f};
    targetScene.cameraTarget = {0.0f, 0.7f, 10.0f};
    FirstPersonGame locking(GameConfig{}, {0.0f, 2.0f, -3.0f},
        Vector3{0.0f, 0.7f, 10.0f});
    BuildFullGameUi(flow, nullptr, nullptr, locking, 0.0, cockpit,
        false, targetScene, list);
    const int readyLeftLocks = CountLockBars(list, 0.20f);
    GameInput chargePunch;
    chargePunch.leftPunchKeyDown = true;
    locking.Update(1.0 / 60.0, chargePunch, 0.0f, 0.0f);
    BuildFullGameUi(flow, nullptr, nullptr, locking, 0.0, cockpit,
        false, targetScene, list);
    if (readyLeftLocks == 0 || CountLockBars(list, 0.20f) != 0 ||
        CountLockBars(list, 1.0f) == 0)
        std::printf("Lock bars ready-left=%d charging-left=%d charging-right=%d state=%d\n",
            readyLeftLocks, CountLockBars(list, 0.20f),
            CountLockBars(list, 1.0f), static_cast<int>(locking.GetLeftArm().GetState()));
    pass &= Check(readyLeftLocks > 0 && CountLockBars(list, 0.20f) == 0 &&
        CountLockBars(list, 1.0f) > 0,
        "Punch charging hides only its own Rocket lock frames");
    flow = {};
    flow.phase = FlowPhase::Tutorial;
    TutorialIntroPresentation briefing;
    briefing.Start();
    briefing.Update();
    BuildFullGameUi(flow, &tutorial, nullptr, player, 0.0, cockpit,
        false, scene, list, 0.0f, 1280, 720, nullptr,
        RadarDisplayMode::CenterOnly, &briefing);
    const int communicationPanel = FindRectangle(list, 940, 54, 320, 124);
    pass &= Check(communicationPanel >= 0 &&
        FindText(list, "ARSENAL CHIEF", 954, 64) >= 0 &&
        FindText(list, "TEST LINK", 1150, 67, 0.8f) < 0 &&
        FindText(list, "ARSENAL CHIEF HERE.", 954, 95) < 0,
        "radio beep opens the communication panel before spoken subtitles");
    for (int tick = 1; tick < TutorialIntroPresentation::kRadioBeepTicks; ++tick)
        briefing.Update();
    BuildFullGameUi(flow, &tutorial, nullptr, player, 0.0, cockpit,
        false, scene, list, 0.0f, 1280, 720, nullptr,
        RadarDisplayMode::CenterOnly, &briefing);
    const int briefingCaption = FindText(list,
        "ARSENAL CHIEF HERE.", 954, 95);
    const int speakingPanel = FindRectangle(list, 940, 54, 320, 124);
    pass &= Check(speakingPanel >= 0 && briefingCaption > speakingPanel &&
        FindText(list, "DO YOU READ ME?", 954, 141) > briefingCaption &&
        list.GetCommands()[speakingPanel].placement == UiPlacement::RightEdge &&
        FindText(list, "PILOT OPERATION VERIFICATION  01 / 06", 360, 112) < 0,
        "briefing uses the right-edge communication panel instead of tutorial controls");
    for (const auto [width, height] : {std::pair{1280, 720},
            std::pair{1600, 900}, std::pair{1600, 1000},
            std::pair{2560, 1080}}) {
        BuildFullGameUi(flow, &tutorial, nullptr, player, 0.0, cockpit,
            false, scene, list, 0.0f, width, height, nullptr,
            RadarDisplayMode::CenterOnly, &briefing);
        const int panel = FindRectangle(list, 940, 54, 320, 124);
        if (panel < 0) {
            pass &= Check(false, "communication panel exists at each viewport size");
            continue;
        }
        const UiLayout layout(static_cast<float>(width),
            static_cast<float>(height));
        const UiBounds bounds = layout.Map(list.GetCommands()[panel]);
        pass &= Check(Near(bounds.left + bounds.width,
                width - 20.0f * layout.safeScale) &&
            bounds.top > 18.0f * layout.safeScale &&
            bounds.top + bounds.height <= height,
            "communication panel stays at the right safe edge below F4");
    }
    briefing.Reset();
    BuildFullGameUi(flow, &tutorial, nullptr, player, 0.0, cockpit,
        false, scene, list, 0.0f, 1280, 720, nullptr,
        RadarDisplayMode::CenterOnly, &briefing);
    pass &= Check(FindRectangle(list, 940, 54, 320, 124) < 0,
        "communication panel clears when the briefing is skipped");

    TutorialHudReveal reveal;
    briefing.Start();
    BuildFullGameUi(flow, &tutorial, nullptr, player, 0.0, cockpit,
        false, scene, list, 0.0f, 1280, 720, nullptr,
        RadarDisplayMode::CenterOnly, &briefing, &reveal);
    const std::size_t beforeShield = list.GetCommands().size();
    pass &= Check(FindText(list, "BASE HP", CenteredTextX("BASE HP", 1.3f),
        12, 1.3f) < 0, "Base HP stays hidden before shield activation");
    reveal.Update(true, false, TutorialStep::VisualLink);
    BuildFullGameUi(flow, &tutorial, nullptr, player, 0.0, cockpit,
        false, scene, list, 0.0f, 1280, 720, nullptr,
        RadarDisplayMode::CenterOnly, &briefing, &reveal);
    pass &= Check(list.GetCommands().size() > beforeShield &&
        FindText(list, "BASE HP", CenteredTextX("BASE HP", 1.3f),
            12, 1.3f) < 0,
        "Base HP first appears at the center during shield activation");
    reveal.CompleteAll();
    BuildFullGameUi(flow, &tutorial, nullptr, player, 0.0, cockpit,
        false, scene, list, 0.0f, 1280, 720, nullptr,
        RadarDisplayMode::CenterOnly, &briefing, &reveal);
    pass &= Check(FindText(list, "BASE HP", CenteredTextX("BASE HP", 1.3f),
        12, 1.3f) >= 0, "Base HP reaches its original destination");

    flow.phase = FlowPhase::Day1;
    cockpit.Start(CockpitMode::QuickStartup);
    CockpitHudReveal cockpitReveal;
    cockpitReveal.StartStartup();
    BuildFullGameUi(flow, nullptr, &day1, player, 0.0, cockpit,
        false, scene, list, 0.0f, 1280, 720, nullptr,
        RadarDisplayMode::Both, nullptr, &cockpitReveal);
    const std::size_t hiddenStartupCommands = list.GetCommands().size();
    cockpitReveal.UpdateStartup(cockpit.GetHudVisibility());
    BuildFullGameUi(flow, nullptr, &day1, player, 0.0, cockpit,
        false, scene, list, 0.0f, 1280, 720, nullptr,
        RadarDisplayMode::Both, nullptr, &cockpitReveal);
    pass &= Check(list.GetCommands().size() > hiddenStartupCommands &&
        FindText(list, "BASE HP", CenteredTextX("BASE HP", 1.3f), 12, 1.3f) < 0 &&
        FindText(list, "COMBAT STARTUP", 460, 152, 1.2f) >= 0,
        "startup draws a centered Base group under readable check text");
    flow.presentation = FlowPresentation::Opening;
    BuildFullGameUi(flow, nullptr, &day1, player, 0.0, cockpit,
        false, scene, list, 0.0f, 1280, 720, nullptr,
        RadarDisplayMode::Both, nullptr, &cockpitReveal);
    const int openingCurtain = FindRectangle(list, 0, -720.0f +
        720.0f * flow.curtainAmount, 1280, 720);
    pass &= Check(FindText(list, "COMBAT STARTUP", 460, 152, 1.2f) >
            openingCurtain &&
        FindText(list, "BASE HP", CenteredTextX("BASE HP", 1.3f), 12, 1.3f) < 0,
        "startup HUD and check text remain visible above the opening curtain");
    flow.presentation = FlowPresentation::Normal;
    cockpit.Reset();
    cockpit.SetEmergency(true, 3.0f);
    cockpitReveal.StartReboot();
    BuildFullGameUi(flow, nullptr, &day1, player, 0.0, cockpit,
        false, scene, list, 0.0f, 1280, 720, nullptr,
        RadarDisplayMode::Both, nullptr, &cockpitReveal);
    pass &= Check(FindText(list, "BASE HP", CenteredTextX("BASE HP", 1.3f),
            12, 1.3f) < 0 &&
        FindText(list, "DODGE", 610, 610, 1.3f) < 0,
        "shutdown keeps all HUD groups hidden before reboot");
    for (int tick = 60; tick >= 6; --tick) {
        cockpit.SetEmergency(true, static_cast<float>(tick) / 60.0f);
        cockpitReveal.UpdateReboot(static_cast<float>(tick) / 60.0f);
    }
    BuildFullGameUi(flow, nullptr, &day1, player, 0.0, cockpit,
        false, scene, list, 0.0f, 1280, 720, nullptr,
        RadarDisplayMode::Both, nullptr, &cockpitReveal);
    pass &= Check(FindText(list, "BASE HP", CenteredTextX("BASE HP", 1.3f),
            12, 1.3f) >= 0 &&
        FindText(list, "DODGE", 610, 610, 1.3f) >= 0 &&
        FindText(list, "FWD", 1151.5f, 440.0f) < 0 &&
        FindRectangle(list, 460, 222, 286, 184) < 0 &&
        FindRectangle(list, 460, 454, 332, 46) < 0 &&
        FindText(list, "SYSTEM ALL GREEN", 470, 465, 1.8f) >= 0,
        "reboot restores six groups without radar or extra text panels");
    cockpit.Reset();
    cockpitReveal.Finish();

    for (const auto [width, height] : {std::pair{1280, 720},
            std::pair{1600, 900}, std::pair{1600, 1000},
            std::pair{2560, 1080}}) {
        UiDrawList original;
        original.SetTextShadowEnabled(true);
        original.SetPlacement(UiPlacement::LeftEdge);
        original.Text("ARMOR", 44, 628, 1.3f, {}, UiTextStyle::OutlinedBold);
        original.Rectangle(164, 634, 13, 10, {});
        const UiLayout layout(static_cast<float>(width),
            static_cast<float>(height));
        const auto groupCenter = [&](const UiDrawList& commands) {
            float left = static_cast<float>(width);
            float top = static_cast<float>(height);
            float right = 0.0f;
            float bottom = 0.0f;
            for (const UiCommand& command : commands.GetCommands()) {
                const UiBounds bounds = layout.Map(command);
                left = std::min(left, bounds.left);
                top = std::min(top, bounds.top);
                right = std::max(right, bounds.left + bounds.width);
                bottom = std::max(bottom, bounds.top + bounds.height);
            }
            return std::pair{(left + right) * 0.5f, (top + bottom) * 0.5f};
        };
        const auto destination = groupCenter(original);
        UiDrawList start = original;
        start.MoveRangeTowardCenter(0, width, height, 0.0f);
        const auto center = groupCenter(start);
        UiDrawList midpoint = original;
        midpoint.MoveRangeTowardCenter(0, width, height, 0.5f);
        const auto middle = groupCenter(midpoint);
        original.MoveRangeTowardCenter(0, width, height, 1.0f);
        pass &= Check(Near(center.first, width * 0.5f) &&
            Near(center.second, height * 0.5f) &&
            Near(middle.first, (center.first + destination.first) * 0.5f) &&
            Near(middle.second, (center.second + destination.second) * 0.5f) &&
            original.GetCommands().front().placement == UiPlacement::LeftEdge &&
            Near(layout.Map(start.GetCommands()[0]).left -
                layout.Map(start.GetCommands()[5]).left,
                layout.Map(midpoint.GetCommands()[0]).left -
                layout.Map(midpoint.GetCommands()[5]).left),
            "HUD group and text shadow move together across aspect ratios");
    }
    return pass ? 0 : 1;
}
