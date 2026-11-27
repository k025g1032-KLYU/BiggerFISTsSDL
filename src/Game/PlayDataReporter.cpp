#include "Game/PlayDataReporter.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace {
TelemetryValue Number(std::int64_t value) { return value; }

const char* PhaseName(FlowPhase phase) {
    switch (phase) {
    case FlowPhase::Title: return "Title";
    case FlowPhase::Prologue: return "Prologue";
    case FlowPhase::Story0: return "Story0";
    case FlowPhase::Tutorial: return "Tutorial";
    case FlowPhase::Story1: return "Story1";
    case FlowPhase::Day1: return "Day1";
    case FlowPhase::Story2: return "Story2";
    case FlowPhase::Day2: return "Day2";
    case FlowPhase::Story3: return "Story3";
    case FlowPhase::Boss: return "Boss";
    case FlowPhase::Ending: return "Ending";
    }
    return "Unknown";
}

const char* StepName(TutorialStep step) {
    switch (step) {
    case TutorialStep::VisualLink: return "VisualLink";
    case TutorialStep::Mobility: return "Mobility";
    case TutorialStep::Punch: return "Punch";
    case TutorialStep::RocketPunch: return "RocketPunch";
    case TutorialStep::Defense: return "Defense";
    case TutorialStep::Dodge: return "Dodge";
    case TutorialStep::Complete: return "Complete";
    }
    return "Unknown";
}

const char* BossModeName(BossMode mode) {
    switch (mode) {
    case BossMode::Entrance: return "Entrance";
    case BossMode::Cruise: return "Cruise";
    case BossMode::Idle: return "Idle";
    case BossMode::Charge: return "Charge";
    case BossMode::Boxer: return "Boxer";
    case BossMode::NeedleCombo: return "NeedleCombo";
    case BossMode::FullBarrage: return "FullBarrage";
    case BossMode::SpreadCounter: return "SpreadBurst";
    case BossMode::UltimateKnockdown: return "UltimateKnockdown";
    case BossMode::UltimateRecovering: return "UltimateRecovering";
    case BossMode::Defeating: return "Defeating";
    case BossMode::Defeated: return "Defeated";
    }
    return "Unknown";
}

const char* AttackName(BossAttackType type) {
    switch (type) {
    case BossAttackType::ChargeImpact: return "ChargeImpact";
    case BossAttackType::ChargeBodyContact: return "ChargeBodyContact";
    case BossAttackType::BoxerStrike: return "BoxerStrike";
    case BossAttackType::NeedleStrike: return "NeedleStrike";
    case BossAttackType::NeedleImpact: return "NeedleImpact";
    case BossAttackType::SpreadBurst: return "SpreadBurst";
    case BossAttackType::CrystalSpike: return "CrystalSpike";
    case BossAttackType::CrystalCube: return "CrystalCube";
    }
    return "Unknown";
}

const char* DistanceBucket(const BattleBoss& boss,
    const FirstPersonGame& player) {
    const Vector3& a = boss.GetPosition();
    const Vector3& b = player.GetPlayer().GetPosition();
    const float distance = std::hypot(a.x - b.x, a.z - b.z);
    if (distance < 4.0f) return "0-4";
    if (distance < 8.0f) return "4-8";
    if (distance < 12.0f) return "8-12";
    return "12+";
}

bool IsBattle(FlowPhase phase) {
    return phase == FlowPhase::Day1 || phase == FlowPhase::Day2 ||
        phase == FlowPhase::Boss;
}

std::string ConfigHash(const std::filesystem::path& directory,
    const std::filesystem::path& encounterDirectory, FlowPhase phase) {
    std::uint64_t hash = 14695981039346656037ull;
    const char* common[] = {"combat-altitude.cfg", "player-combat.cfg", "enemy-combat.cfg",
        "projectile-combat.cfg", "boss-combat.cfg", "unit-collision.cfg"};
    const auto add = [&](const std::filesystem::path& root, const char* name) {
        std::ifstream file(root / name, std::ios::binary);
        for (const unsigned char character : std::string(name))
            hash = (hash ^ character) * 1099511628211ull;
        if (!file) hash = (hash ^ 0xffu) * 1099511628211ull;
        char character = 0;
        while (file.get(character))
            hash = (hash ^ static_cast<unsigned char>(character)) *
                1099511628211ull;
    };
    for (const char* name : common) add(directory, name);
    if (phase == FlowPhase::Day1)
        add(encounterDirectory, "day1-encounter.cfg");
    if (phase == FlowPhase::Day2)
        add(encounterDirectory, "day2-encounter.cfg");
    std::ostringstream output;
    output << std::hex << std::setw(16) << std::setfill('0') << hash;
    return output.str();
}
}

void PlayDataReporter::ResetBattleCounters() {
    punchLeft_ = punchRight_ = rocketLeft_ = rocketRight_ = 0;
    punchHits_ = rocketHits_ = ultimateHits_ = ultimateUses_ = 0;
    dodgeUses_ = chargeCancels_ = shieldHits_ = healthHits_ = 0;
    projectileHits_ = chargeHits_ = burstHits_ = otherHits_ = 0;
    wave_ = -1;
    bossAttackIds_.clear();
    bossMode_ = BossMode::Entrance;
    lastDamageSource_.clear();
}

TelemetryFields PlayDataReporter::BattleSnapshot(const CombatSession& battle,
    const FirstPersonGame& player) const {
    return {{"phase", std::string(PhaseName(phase_))},
        {"wave", Number(battle.GetWaveIndex() + 1)},
        {"wave_count", Number(battle.GetWaveCount())},
        {"player_hp", Number(player.GetVitality().GetHitPoints())},
        {"shield_layers", Number(player.GetVitality().GetShieldLayers())},
        {"generator_hp", Number(battle.GetGeneratorHitPoints())},
        {"base_hp", Number(battle.GetBaseHitPoints())},
        {"attempt", Number(attempt_)},
        {"config_hash", configHash_}};
}

void PlayDataReporter::CountPlayerEvents(const FirstPersonGame& player) {
    const FirstPersonEvents& events = player.GetEvents();
    punchLeft_ += events.leftPunchBegan;
    punchRight_ += events.rightPunchBegan;
    rocketLeft_ += events.leftRocketLaunched;
    rocketRight_ += events.rightRocketLaunched;
    ultimateUses_ += events.ultimateLaunched;
    dodgeUses_ += events.dodgeStarted;
    for (const CombatHitEvent& hit : events.targetHits) {
        if (hit.attackType == PunchArmAttackType::Punch) ++punchHits_;
        else if (hit.attackType == PunchArmAttackType::RocketPunch) ++rocketHits_;
        else ++ultimateHits_;
    }
    for (const PlayerHitFeedback& hit : events.playerHits) {
        if (!hit.result.wasApplied) continue;
        if (hit.result.shieldLayersLost > 0) ++shieldHits_;
        if (hit.result.didDamageHitPoints) ++healthHits_;
        if (hit.result.didDamageHitPoints) {
            switch (hit.type) {
            case PlayerHitType::Projectile: lastDamageSource_ = "projectile"; break;
            case PlayerHitType::ChargeUnit: lastDamageSource_ = "charge"; break;
            case PlayerHitType::BossSpreadBurst: lastDamageSource_ = "spread_burst"; break;
            default: lastDamageSource_ = "other"; break;
            }
        }
        switch (hit.type) {
        case PlayerHitType::Projectile: ++projectileHits_; break;
        case PlayerHitType::ChargeUnit: ++chargeHits_; break;
        case PlayerHitType::BossSpreadBurst: ++burstHits_; break;
        default: ++otherHits_; break;
        }
    }
    const PunchArmState left = player.GetLeftArm().GetState();
    const PunchArmState right = player.GetRightArm().GetState();
    if ((leftState_ == PunchArmState::Charging ||
         leftState_ == PunchArmState::Charged) &&
        left == PunchArmState::Ready && !events.leftPunchBegan &&
        !events.leftRocketLaunched) ++chargeCancels_;
    if ((rightState_ == PunchArmState::Charging ||
         rightState_ == PunchArmState::Charged) &&
        right == PunchArmState::Ready && !events.rightPunchBegan &&
        !events.rightRocketLaunched) ++chargeCancels_;
    leftState_ = left;
    rightState_ = right;
}

void PlayDataReporter::RecordBoss(std::uint64_t tick,
    const CombatSession& battle, const FirstPersonGame& player) {
    const BattleBoss* boss = battle.GetBoss();
    if (!boss) return;
    if (boss->GetMode() != bossMode_) {
        bossMode_ = boss->GetMode();
        bossMoveStartTick_ = tick;
        if (bossMode_ != BossMode::Idle && bossMode_ != BossMode::Entrance)
            telemetry_.Record("boss_move_start", tick,
                {{"move", std::string(BossModeName(bossMode_))},
                 {"distance_bucket", std::string(DistanceBucket(*boss, player))},
                 {"trigger", std::string(bossMode_ == BossMode::SpreadCounter
                     ? boss->GetSpreadTriggerName() : "behavior")}});
    }
    for (const BossAttackEvent& attack : battle.GetActiveBossAttacks()) {
        if (attack.attackId != 0 &&
            !bossAttackIds_.insert(attack.attackId).second) continue;
        telemetry_.Record("boss_move_release", tick,
            {{"move", std::string(AttackName(attack.type))},
             {"duration_ticks", Number(tick - bossMoveStartTick_)},
             {"distance_bucket", std::string(DistanceBucket(*boss, player))}});
    }
    for (const BossAttackEvent& contact : battle.GetBossAttackContacts())
        telemetry_.Record("boss_move_hit", tick,
            {{"move", std::string(AttackName(contact.type))},
             {"distance_bucket", std::string(DistanceBucket(*boss, player))}});
}

void PlayDataReporter::EndBattle(std::uint64_t tick,
    const CombatSession& battle, const FirstPersonGame& player) {
    TelemetryFields result = BattleSnapshot(battle, player);
    result.emplace_back("result", std::string(
        battle.GetPhase() == BattlePhase::Clear ? "clear" : "game_over"));
    result.emplace_back("duration_ticks", Number(tick - battleStartTick_));
    if (battle.GetPhase() == BattlePhase::GameOver)
        result.emplace_back("reason", std::string(
            battle.GetBaseHitPoints() <= 0 ? "base" :
            lastDamageSource_.empty() ? "player" : lastDamageSource_));
    telemetry_.Record("battle_end", tick, result);
    TelemetryFields summary = {{"phase", std::string(PhaseName(phase_))},
        {"attempt", Number(attempt_)}, {"punch_left", Number(punchLeft_)},
        {"config_hash", configHash_},
        {"punch_right", Number(punchRight_)},
        {"rocket_left", Number(rocketLeft_)},
        {"rocket_right", Number(rocketRight_)},
        {"punch_hits", Number(punchHits_)},
        {"rocket_hits", Number(rocketHits_)},
        {"ultimate_hits", Number(ultimateHits_)},
        {"ultimate_uses", Number(ultimateUses_)},
        {"dodge_uses", Number(dodgeUses_)},
        {"charge_cancels", Number(chargeCancels_)},
        {"shield_hits", Number(shieldHits_)},
        {"health_hits", Number(healthHits_)},
        {"projectile_hits", Number(projectileHits_)},
        {"charge_hits", Number(chargeHits_)},
        {"burst_hits", Number(burstHits_)},
        {"other_hits", Number(otherHits_)}};
    telemetry_.Record("battle_summary", tick, summary);
    telemetry_.RequestFlush();
}

void PlayDataReporter::Update(std::uint64_t tick, FlowPhase phase,
    FlowPhase phaseBeforeInput,
    const TutorialSession* tutorial, const CombatSession* battle,
    const FirstPersonGame& player, const GameInput& input) {
    if (ended_ || !telemetry_.IsEnabled() || telemetry_.NeedsNotice()) return;
    if (!started_) {
        started_ = true;
        phase_ = phase;
        phaseStartTick_ = tick;
        telemetry_.Record("session_start", tick);
        telemetry_.Record("phase_enter", tick,
            {{"phase", std::string(PhaseName(phase))}});
        if (phase == FlowPhase::Tutorial)
            telemetry_.Record("tutorial_step_start", tick,
                {{"step", std::string(StepName(TutorialStep::VisualLink))}});
    }
    lastTick_ = tick;
    if (!gamepadUsed_ && input.gamepadGameplayInput &&
        (phaseBeforeInput == FlowPhase::Tutorial || IsBattle(phaseBeforeInput))) {
        gamepadUsed_ = true;
        telemetry_.Record("gamepad_used", tick);
    }
    if (tick % 3600 == 0)
        telemetry_.Record("session_heartbeat", tick,
            {{"phase", std::string(PhaseName(phase))}});
    const bool skipped = (input.skipPhase.pressed &&
        (IsBattle(phaseBeforeInput) || phaseBeforeInput == FlowPhase::Tutorial)) ||
        (input.skip.pressed && phaseBeforeInput != FlowPhase::Title);
    if (skipped && !skipRecorded_) {
        skipRecorded_ = true;
        telemetry_.Record("phase_skip", tick,
            {{"phase", std::string(PhaseName(phaseBeforeInput))},
             {"step", std::string(phaseBeforeInput == FlowPhase::Tutorial
                 ? StepName(tutorialStep_) : "None")}});
    }
    if (phase != phase_) {
        if (phase_ == FlowPhase::Tutorial && tutorialStep_ != TutorialStep::Complete)
            telemetry_.Record("tutorial_step_end", tick,
                {{"step", std::string(StepName(tutorialStep_))},
                 {"duration_ticks", Number(tick - tutorialStartTick_)},
                 {"left_hit", tutorialLeftHit_},
                 {"right_hit", tutorialRightHit_},
                 {"reminders", Number(reminders_)},
                 {"skipped", skipped}});
        if (phase_ == FlowPhase::Tutorial && practiceStarted_)
            telemetry_.Record("practice_end", tick,
                {{"practice_ticks", Number(tick - practiceStartTick_)},
                 {"reason", std::string("phase_change")}});
        telemetry_.Record("phase_exit", tick,
            {{"phase", std::string(PhaseName(phase_))},
             {"next_phase", std::string(PhaseName(phase))},
             {"duration_ticks", Number(tick - phaseStartTick_)}});
        phase_ = phase;
        phaseStartTick_ = tick;
        telemetry_.Record("phase_enter", tick,
            {{"phase", std::string(PhaseName(phase))}});
        telemetry_.RequestFlush();
        tutorialStep_ = TutorialStep::VisualLink;
        tutorialStartTick_ = tick;
        reminders_ = 0;
        tutorialLeftHit_ = tutorialRightHit_ = false;
        battlePhase_ = BattlePhase::Ready;
        attempt_ = 0;
        ResetBattleCounters();
        shieldBroken_ = false;
        skipRecorded_ = false;
        practiceStarted_ = false;
        if (phase == FlowPhase::Tutorial)
            telemetry_.Record("tutorial_step_start", tick,
                {{"step", std::string(StepName(TutorialStep::VisualLink))}});
    }
    if (phase == FlowPhase::Tutorial && tutorial) {
        if (tutorial->GetStep() == tutorialStep_) {
            tutorialLeftHit_ |= tutorial->HasLeftHit();
            tutorialRightHit_ |= tutorial->HasRightHit();
        }
        if (tutorial->GetStep() != tutorialStep_) {
            telemetry_.Record("tutorial_step_end", tick,
                {{"step", std::string(StepName(tutorialStep_))},
                 {"duration_ticks", Number(tick - tutorialStartTick_)},
                 {"left_hit", tutorialLeftHit_},
                 {"right_hit", tutorialRightHit_},
                 {"reminders", Number(reminders_)},
                 {"skipped", input.skip.pressed || input.skipPhase.pressed}});
            tutorialStep_ = tutorial->GetStep();
            tutorialStartTick_ = tick;
            reminders_ = 0;
            tutorialLeftHit_ = tutorialRightHit_ = false;
            if (!tutorial->IsComplete())
                telemetry_.Record("tutorial_step_start", tick,
                    {{"step", std::string(StepName(tutorialStep_))}});
        }
    }
    if (!IsBattle(phase) || !battle || battle->IsPractice()) {
        if (phase == FlowPhase::Tutorial && tutorial && tutorial->IsComplete() &&
            battle && battle->IsPractice()) {
            if (!practiceStarted_) {
                practiceStarted_ = true;
                practiceStartTick_ = tick;
            }
        }
        return;
    }
    if (battle->GetPhase() == BattlePhase::Playing ||
        battlePhase_ == BattlePhase::Playing)
        CountPlayerEvents(player);
    if (battle->GetPhase() != battlePhase_) {
        const BattlePhase previous = battlePhase_;
        battlePhase_ = battle->GetPhase();
        if (battlePhase_ == BattlePhase::Countdown ||
            (battlePhase_ == BattlePhase::Playing && previous == BattlePhase::Ready)) {
            ++attempt_;
            battleStartTick_ = tick;
            ResetBattleCounters();
            configHash_ = ConfigHash(configDirectory_, encounterDirectory_, phase_);
            TelemetryFields snapshot = BattleSnapshot(*battle, player);
            telemetry_.Record("battle_start", tick, snapshot);
            if (attempt_ > 1)
                telemetry_.Record("battle_retry", tick, snapshot);
        }
        if (battlePhase_ == BattlePhase::Clear ||
            battlePhase_ == BattlePhase::GameOver) {
            if (wave_ >= 0)
                telemetry_.Record("wave_end", tick,
                    {{"phase", std::string(PhaseName(phase_))},
                     {"wave", Number(wave_ + 1)},
                     {"duration_ticks", Number(tick - waveStartTick_)}});
            EndBattle(tick, *battle, player);
        }
    }
    if (battlePhase_ == BattlePhase::Playing &&
        wave_ != battle->GetWaveIndex()) {
        if (wave_ >= 0)
            telemetry_.Record("wave_end", tick,
                {{"phase", std::string(PhaseName(phase_))},
                 {"wave", Number(wave_ + 1)},
                 {"duration_ticks", Number(tick - waveStartTick_)}});
        wave_ = battle->GetWaveIndex();
        waveStartTick_ = tick;
        telemetry_.Record("wave_start", tick,
            {{"phase", std::string(PhaseName(phase_))},
             {"wave", Number(wave_ + 1)}});
    }
    if (!shieldBroken_ && battle->GetDefenseState() !=
            DefenseState::ShieldActive) {
        shieldBroken_ = true;
        telemetry_.Record("shield_broken", tick, BattleSnapshot(*battle, player));
    }
    RecordBoss(tick, *battle, player);
}

void PlayDataReporter::Reminder(std::uint64_t tick) {
    if (!telemetry_.IsEnabled() || phase_ != FlowPhase::Tutorial) return;
    ++reminders_;
    telemetry_.Record("tutorial_reminder", tick,
        {{"step", std::string(StepName(tutorialStep_))}});
}

void PlayDataReporter::End(std::uint64_t tick) {
    if (ended_) return;
    ended_ = true;
    if (!started_ || !telemetry_.IsEnabled()) return;
    if (practiceStarted_)
        telemetry_.Record("practice_end", tick,
            {{"practice_ticks", Number(tick - practiceStartTick_)},
             {"reason", std::string("quit")}});
    telemetry_.Record("phase_exit", tick,
        {{"phase", std::string(PhaseName(phase_))},
         {"duration_ticks", Number(tick - phaseStartTick_)},
         {"reason", std::string("quit")}});
    telemetry_.Record("session_end", tick,
        {{"phase", std::string(PhaseName(phase_))}});
    telemetry_.RequestFlush();
}
