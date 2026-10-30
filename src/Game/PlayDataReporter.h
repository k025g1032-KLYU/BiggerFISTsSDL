#pragma once

#include "Game/GameFlow.h"
#include "Gameplay/Tutorial/TutorialSession.h"
#include "Gameplay/Combat/CombatSession.h"
#include "Platform/PlayTelemetry.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_set>

class PlayDataReporter {
public:
    PlayDataReporter(PlayTelemetry& telemetry,
        std::filesystem::path configDirectory,
        std::filesystem::path encounterDirectory)
        : telemetry_(telemetry), configDirectory_(std::move(configDirectory)),
          encounterDirectory_(std::move(encounterDirectory)) {}
    void Update(std::uint64_t tick, FlowPhase phase, FlowPhase phaseBeforeInput,
        const TutorialSession* tutorial, const CombatSession* battle,
        const FirstPersonGame& player, const GameInput& input);
    void Reminder(std::uint64_t tick);
    void End(std::uint64_t tick);

private:
    void EndBattle(std::uint64_t tick, const CombatSession& battle,
        const FirstPersonGame& player);
    TelemetryFields BattleSnapshot(const CombatSession& battle,
        const FirstPersonGame& player) const;
    void CountPlayerEvents(const FirstPersonGame& player);
    void RecordBoss(std::uint64_t tick, const CombatSession& battle,
        const FirstPersonGame& player);
    void ResetBattleCounters();

    PlayTelemetry& telemetry_;
    std::filesystem::path configDirectory_;
    std::filesystem::path encounterDirectory_;
    std::string configHash_;
    FlowPhase phase_ = FlowPhase::Title;
    BattlePhase battlePhase_ = BattlePhase::Ready;
    TutorialStep tutorialStep_ = TutorialStep::VisualLink;
    BossMode bossMode_ = BossMode::Entrance;
    std::uint64_t phaseStartTick_ = 0;
    std::uint64_t tutorialStartTick_ = 0;
    std::uint64_t battleStartTick_ = 0;
    std::uint64_t waveStartTick_ = 0;
    std::uint64_t bossMoveStartTick_ = 0;
    std::uint64_t lastTick_ = 0;
    int wave_ = -1;
    int attempt_ = 0;
    int reminders_ = 0;
    int punchLeft_ = 0;
    int punchRight_ = 0;
    int rocketLeft_ = 0;
    int rocketRight_ = 0;
    int punchHits_ = 0;
    int rocketHits_ = 0;
    int ultimateHits_ = 0;
    int ultimateUses_ = 0;
    int dodgeUses_ = 0;
    int chargeCancels_ = 0;
    int shieldHits_ = 0;
    int healthHits_ = 0;
    int projectileHits_ = 0;
    int chargeHits_ = 0;
    int burstHits_ = 0;
    int otherHits_ = 0;
    std::string lastDamageSource_;
    bool started_ = false;
    bool gamepadUsed_ = false;
    bool ended_ = false;
    bool shieldBroken_ = false;
    bool skipRecorded_ = false;
    bool practiceStarted_ = false;
    bool tutorialLeftHit_ = false;
    bool tutorialRightHit_ = false;
    std::uint64_t practiceStartTick_ = 0;
    PunchArmState leftState_ = PunchArmState::Ready;
    PunchArmState rightState_ = PunchArmState::Ready;
    std::unordered_set<std::uint64_t> bossAttackIds_;
};
