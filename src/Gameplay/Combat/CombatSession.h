#pragma once

#include "Game/FirstPersonGame.h"
#include "Gameplay/Combat/BattleMode.h"
#include "Gameplay/Combat/BattleProjectileType.h"
#include "Gameplay/Combat/BattleProjectileDefinition.h"
#include "Gameplay/Combat/EncounterDirector.h"
#include "Gameplay/Combat/BattleBoss.h"
#include "Gameplay/Combat/BattleFeedbackEvent.h"
#include "Data/BattleCombatConfig.h"

#include <cstdint>
#include <cstddef>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

enum class BattlePhase { Ready, Countdown, Playing, Clear, GameOver };
enum class BattleAttackType { Punch, RocketPunch, Ultimate };

struct BossAttackTransmission {
    static constexpr double kDurationSeconds = 4.0;
    static constexpr double kFadeSeconds = 0.3;
    BossMode attack;
    double elapsedSeconds = 0.0;
};

struct BattleAttackImpact {
    BattleAttackType type = BattleAttackType::Punch;
    Vector3 previousPosition{};
    Vector3 position{};
};

struct BattleEnemy {
    std::string id;
    BattleEnemyType type = BattleEnemyType::MissileUnit;
    Vector3 position{};
    Vector3 previousPosition{};
    Vector3 velocity{};
    float attackTimer = 0.0f;
    float stateTimer = 0.0f;
    float visualAge = 0.0f;
    float previousVisualAge = 0.0f;
    float visualYaw = 0.0f;
    float previousVisualYaw = 0.0f;
    float carriedBombScale = 1.0f;
    enum class MissileState { Patrolling, FireWindup, FireRecovery }
        missileState = MissileState::Patrolling;
    float travelSpeed = 0.0f;
    float combatHeight = 4.55f;
    float rotation = 0.0f;
    int lane = 0;
    int encounterWaveIndex = -1;
    std::size_t spawnGroupIndex = 0;
    bool deployed = false;
    enum class DeploymentState { Dropping, Landed, TakingOff, Deployed }
        deploymentState = DeploymentState::Dropping;
    bool defeated = false;
    Vector3 defeatVelocity{};
    Vector3 defeatRotation{};
    Vector3 previousDefeatRotation{};
    enum class ChargeState {
        Approaching, Repositioning, ReacquiringTarget, Preparing, Charging,
        Impact, HitBraking, MissBraking
    } chargeState = ChargeState::Approaching;
    Vector3 chargeDirection{0.0f, 0.0f, -1.0f};
    Vector3 chargeTarget{};
    float chargeTimer = 0.0f;
    bool chargeDamageActiveThisStep = false;
    bool chargeDashingThisStep = false;
    bool chargeReachedObstacle = false;
    bool chargePassedTarget = false;
    float chargeBrakingSpeed = 0.0f;
};

struct BattleProjectile {
    std::string id;
    BattleProjectileType type = BattleProjectileType::BaseAttackMissile;
    BattleProjectileDefinition definition{};
    Vector3 position{};
    Vector3 previousPosition{};
    Vector3 forwardPosition{};
    float age = 0.0f;
    float previousAge = 0.0f;
    float phase = 0.0f;
    Vector3 direction{0.0f, 0.0f, -1.0f};
    Vector3 previousDirection{0.0f, 0.0f, -1.0f};
    Vector3 turnStartDirection{0.0f, 0.0f, -1.0f};
    Vector3 targetPosition{};
    enum class MissileFlightState { Outbound, Turning, BaseRun }
        missileFlightState = MissileFlightState::Outbound;
    float turnTimer = 0.0f;
    bool outsideBounds = false;
};

enum class BattleVisualEffect { ShieldHit, Explosion };

constexpr float BattleVisualEffectDuration(BattleVisualEffect effect) {
    return effect == BattleVisualEffect::ShieldHit ? 0.46f : 0.97f;
}

struct BattleVisualEvent {
    BattleVisualEffect effect = BattleVisualEffect::Explosion;
    Vector3 position{};
    float scale = 1.0f;
    ShieldImpactState shieldImpact = ShieldImpactState::None;
};

inline std::optional<BattleVisualEvent> MakeShieldHitVisualEvent(
    const PlayerHitFeedback& hit, const Vector3& center) {
    if (!hit.result.wasApplied || hit.result.shieldLayersLost <= 0 ||
        hit.result.shieldImpact == ShieldImpactState::None)
        return std::nullopt;
    return BattleVisualEvent{BattleVisualEffect::ShieldHit, center,
        1.0f, hit.result.shieldImpact};
}

enum class BattleHitboxKind {
    Enemy, Projectile, BossCore, BossAttack, PlayerAttack,
    DefenseGenerator, Base
};

enum class DefenseState { ShieldActive, ShieldFading, BaseExposed };
struct DefenseShockwaveState {
    bool active = false;
    Vector3 center{};
    float previousRadius = 0.0f;
    float radius = 0.0f;
    float elapsed = 0.0f;
};
struct BattleHitbox {
    std::string id;
    BattleHitboxKind kind = BattleHitboxKind::Enemy;
    Vector3 previousCenter{};
    Vector3 center{};
    Vector3 facing{0.0f, 0.0f, -1.0f};
    float radius = 0.0f;
};

class CombatSession {
public:
    CombatSession(BattlePreviewKind kind, FirstPersonGame& player,
        EncounterConfig encounter = {}, BattleCombatConfig config = {});
    void Start(bool skipCountdown = false);
    void Reset();
    void Update(float seconds, const GameInput& input, float mouseX, float mouseY,
        bool allowPreviewTestCommands = false);
    bool ApplyTargetDamage(std::string_view id, int damage,
        bool emitUltimateImpact = false);
    bool ApplyTargetDamage(std::string_view id, int damage,
        const BattleAttackImpact& impact, bool emitUltimateImpact = false);

    BattlePhase GetPhase() const { return phase_; }
    float GetCountdownRemaining() const { return countdown_; }
    int GetBaseHitPoints() const { return baseHitPoints_; }
    int GetBaseMaximumHitPoints() const { return baseMaximumHitPoints_; }
    int GetGeneratorHitPoints() const { return generatorHitPoints_; }
    int GetGeneratorMaximumHitPoints() const {
        return generatorMaximumHitPoints_;
    }
    DefenseState GetDefenseState() const { return defenseState_; }
    const DefenseShockwaveState& GetDefenseShockwave() const {
        return defenseShockwave_;
    }
    float GetDefenseWarningRemaining() const {
        return defenseWarningRemaining_;
    }
    bool IsDefenseBarrierActive() const {
        return defenseState_ != DefenseState::BaseExposed;
    }
    float GetDefenseBarrierOpacity() const;
    int GetWaveIndex() const { return director_.GetWaveIndex(); }
    int GetWaveCount() const { return director_.GetWaveCount(); }
    const std::vector<BattleEnemy>& GetEnemies() const { return enemies_; }
    const std::vector<BattleProjectile>& GetProjectiles() const { return projectiles_; }
    const EncounterDirector& GetDirector() const { return director_; }
    void SetEncounterConfig(EncounterConfig config);
    const BattleCombatConfig& GetConfig() const { return config_; }
    const BattleBoss* GetBoss() const { return boss_ ? &*boss_ : nullptr; }
    const std::optional<BossAttackTransmission>& GetBossAttackTransmission() const {
        return bossTransmission_;
    }
    const FirstPersonGame& GetPlayerGame() const { return player_; }
    const std::vector<BattleFeedbackEvent>& GetFeedbackEvents() const {
        return feedbackEvents_;
    }
    const std::vector<BattleVisualEvent>& GetVisualEvents() const {
        return visualEvents_;
    }
    const std::vector<BossAttackEvent>& GetActiveBossAttacks() const {
        return activeBossAttacks_;
    }
    const std::vector<BossAttackEvent>& GetBossAttackContacts() const {
        return bossAttackContacts_;
    }
    bool HasActiveExplosionEffects() const {
        return explosionRemaining_ > 0.0f;
    }
    std::vector<BattleHitbox> GetHitboxes() const;
    bool IsPractice() const { return kind_ == BattlePreviewKind::Practice; }
    const char* GetPracticePatternName() const;
    const char* GetEnemyPracticePatternName() const;
    const char* GetProjectilePracticePatternName() const;

private:
    bool ApplyTargetDamageImpl(std::string_view id, int damage,
        const BattleAttackImpact* impact, bool emitUltimateImpact);
    void BeginPlaying();
    bool SpawnEnemy(const EnemySpawnPlan& plan, float attackDelayOffset = 0.0f,
        std::optional<float> initialBomberRotation = std::nullopt,
        std::optional<std::size_t> spawnGroupIndex = std::nullopt);
    void SpawnProjectile(BattleProjectileType type, const Vector3& position,
        const Vector3& direction = {0.0f, 0.0f, -1.0f}, float phase = 0.0f,
        bool playLaunchSound = false);
    void UpdateEnemies(float seconds);
    void UpdateChargeEnemy(BattleEnemy& enemy, float seconds);
    void UpdateBoss(float seconds);
    void UpdateProjectiles(float seconds);
    void ResolveProjectileImpacts();
    void ResolveChargeImpacts();
    void ResolveUnitBodies(float seconds);
    void UpdateDefenseBarrier(float seconds);
    void UpdateDefenseShockwave(float seconds);
    void BreakDefenseGenerator();
    Vector3 GetDefenseTargetPosition() const;
    float GetBattlefieldMinimumZ() const;
    void ProcessPlayerHits();
    void ProcessUltimateHits();
    PlayerHitResult ReceivePlayerHit(PlayerHitType type,
        const Vector3& pushDirection = {0.0f, 0.0f, 1.0f},
        bool bossNeedleHit = false);
    void EmitExplosion(const Vector3& position, float scale = 1.0f);
    void ProcessPlayerHitVisuals();
    std::vector<int> CountActiveEnemyGroups() const;
    std::string NextTargetId();
    void ApplyPracticeCommand(PracticeCommand command);
    void TriggerBossNeedleComboTest();
    void UpdateBossTransmission(float seconds);
    void UpdatePracticePattern(float seconds);
    void AdvancePracticePattern(PracticeCommand pattern, float seconds,
        float& timer, int& index);

    BattlePreviewKind kind_ = BattlePreviewKind::None;
    FirstPersonGame& player_;
    EncounterDirector director_;
    BattleCombatConfig config_;
    BattlePhase phase_ = BattlePhase::Ready;
    std::vector<BattleEnemy> enemies_;
    std::vector<BattleProjectile> projectiles_;
    std::optional<BattleBoss> boss_;
    std::optional<BossAttackTransmission> bossTransmission_;
    std::uint64_t nextId_ = 1;
    std::mt19937 random_{0xB16F157u};
    float countdown_ = 0.0f;
    int generatorHitPoints_ = 14;
    int generatorMaximumHitPoints_ = 14;
    int baseHitPoints_ = 1;
    int baseMaximumHitPoints_ = 1;
    DefenseState defenseState_ = DefenseState::ShieldActive;
    float defenseFadeRemaining_ = 0.0f;
    float defenseWarningRemaining_ = 0.0f;
    DefenseShockwaveState defenseShockwave_{};
    std::unordered_set<std::string> shockwaveTargets_;
    std::unordered_set<std::string> ultimateHitIds_;
    std::unordered_set<std::uint64_t> bossAttackHits_;
    struct ContactInertia {
        Vector3 velocity{};
        float remaining = 0.0f;
    };
    std::unordered_map<std::string, ContactInertia> contactInertia_;
    std::vector<BattleFeedbackEvent> feedbackEvents_;
    std::vector<BattleVisualEvent> visualEvents_;
    float explosionRemaining_ = 0.0f;
    std::vector<BossAttackEvent> activeBossAttacks_;
    std::vector<BossAttackEvent> bossAttackContacts_;
    PracticeCommand practicePattern_ = PracticeCommand::None;
    PracticeCommand enemyPattern_ = PracticeCommand::None;
    PracticeCommand projectilePattern_ = PracticeCommand::None;
    float enemyPatternTimer_ = 0.0f;
    float projectilePatternTimer_ = 0.0f;
    int enemyPatternIndex_ = 0;
    int projectilePatternIndex_ = 0;
    int practiceLaneCursor_ = 2;
};
