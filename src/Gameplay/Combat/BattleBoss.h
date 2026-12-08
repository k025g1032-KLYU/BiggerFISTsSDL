#pragma once

#include "Data/BattleCombatConfig.h"
#include "Math/MathTypes.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

enum class BossMode {
    Entrance, Cruise, Idle, Charge, Boxer, NeedleCombo, FullBarrage,
    SpreadCounter, UltimateKnockdown, UltimateRecovering, Defeating, Defeated
};

enum class BossNeedlePose { Cruise, Spread, NeedleStrike, ChargeForm };

enum class BossAttackType {
    ChargeImpact, ChargeBodyContact, BoxerStrike, NeedleStrike,
    NeedleImpact, SpreadBurst,
    CrystalSpike, CrystalCube
};

struct BossAttackEvent {
    BossAttackType type = BossAttackType::ChargeImpact;
    Vector3 position{};
    Vector3 previousPosition{};
    float radius = 0.0f;
    std::uint64_t attackId = 0;
    Vector3 direction{0.0f, 0.0f, -1.0f};
    float oscillationPhase = 0.0f;
};

struct BossCrystalSlot {
    Vector3 position{};
    float launchTime = 0.0f;
    float reloadTime = 0.0f;
    bool consumed = false;
};

struct BossPlayerThreat {
    std::array<bool, 2> isPunchCharged{};
    std::array<bool, 2> isRocketCharged{};
    std::array<bool, 2> isChargedRocketAimedAtCore{};
    bool hasIncomingRocketPunch = false;
};

struct BossPartPose {
    Vector3 translation{};
    Vector3 rotation{};
    Vector3 rootTranslation{};
};

struct BossVisualPose {
    Vector3 rootRotation{};
    Vector3 coreRotation{};
    std::array<BossPartPose, 3> cones{};
    std::array<float, 3> needleCharge{};
    std::array<BossPartPose, 6> spikes{};
    std::array<BossPartPose, 4> cubes{};
    float spreadSpin = 0.0f;
    float crystalAngle = 0.0f;
};

struct BossBarrageRing {
    float radius = 0.0f;
    float opacity = 0.0f;
};

class BattleBoss {
public:
    explicit BattleBoss(BossCombatConfig config = {});
    void Reset(const Vector3& position);
    std::vector<BossAttackEvent> Update(float seconds,
        const Vector3& playerPosition, const BossPlayerThreat& threat = {});
    bool ReceiveHit(int damage);
    void ApplyKnockback(const Vector3& impactPosition, float distance);
    void BeginUltimateKnockdown(const Vector3& direction);
    void SetDefeatLaunchDirection(const Vector3& direction);
    bool RegisterNeedleStrikeHit(std::uint64_t attackId);
    bool RegisterChargeTipHit(std::uint64_t attackId);
    bool RegisterChargeBodyContact(std::uint64_t attackId);
    void BeginBehavior(BossMode mode);
    void CyclePracticeNeedlePose();

    BossMode GetMode() const { return mode_; }
    BossNeedlePose GetNeedlePose() const { return needlePose_; }
    const Vector3& GetPosition() const { return position_; }
    const Vector3& GetPreviousPosition() const { return previousPosition_; }
    const Vector3& GetChargeDirection() const { return chargeDirection_; }
    const Vector3& GetNeedleComboDirection() const { return needleVisualDirection_; }
    int GetHitPoints() const { return hitPoints_; }
    int GetMaximumHitPoints() const { return config_.coreHitPoints; }
    bool IsDefeated() const { return mode_ == BossMode::Defeated; }
    bool IsChargeDashing() const {
        return mode_ == BossMode::Charge &&
            (chargePhase_ == ChargePhase::Charging || chargeDashingThisStep_);
    }
    bool IsUltimateKnockedDown() const {
        return mode_ == BossMode::UltimateKnockdown ||
            mode_ == BossMode::UltimateRecovering;
    }
    float GetModeTime() const { return modeTime_; }
    std::optional<float> GetSpecialReleaseElapsed() const;
    std::optional<BossBarrageRing> GetBarrageRing() const;
    const char* GetSpreadTriggerName() const { return spreadTriggerName_; }
    bool IsRocketDodging() const { return rocketDodgeTimer_ > 0.0f; }
    bool DidBeginRocketDodgeThisStep() const { return beganRocketDodgeThisStep_; }
    bool DidBeginCrystalLaunchThisStep() const {
        return beganCrystalLaunchThisStep_;
    }
    bool DidBeginChargeThisStep() const {
        return beganChargeThisStep_;
    }
    bool DidBeginNeedleDashThisStep() const {
        return beganNeedleDashThisStep_;
    }
    bool DidBeginStrikeThisStep() const {
        return beganStrikeThisStep_;
    }
    bool DidEmitDefeatSmallExplosionThisStep() const {
        return emittedDefeatSmallExplosionThisStep_;
    }
    const Vector3& GetDefeatSmallExplosionPosition() const {
        return defeatSmallExplosionPosition_;
    }
    const std::array<BossCrystalSlot, 6>& GetSpikeSlots() const { return spikeSlots_; }
    const std::array<BossCrystalSlot, 4>& GetCubeSlots() const { return cubeSlots_; }
    float GetCoreHitFlashRemaining() const { return coreHitFlashRemaining_; }
    BossVisualPose GetVisualPose() const;
    BossVisualPose GetInterpolatedVisualPose(float alpha) const;
    void SetBattlefieldMinimumZ(float minimumZ) {
        battlefieldMinimumZ_ = minimumZ;
    }
    void ApplyUnitCollisionPosition(const Vector3& position);

private:
    enum class ChargePhase { Preparing, Charging, Impact, WallImpact };
    enum class DefeatPhase { Airborne, Bounce, Pause };
    enum class BarragePhase { TurningUp, Ascending, LevelingOut,
        MovingToDeployment, TurningDown, Diving, TurningToSpread,
        Firing, ChargeTransition };
    enum class CruisePhase { TakingOff, Flying, Landing };
    enum class BoxerPhase { Approaching, EntryWindup, EntryDashing,
        Orbiting, ClosingStep, WindingUp, Holding, Striking, Recovering,
        Evading };
    enum class SpreadCounterPhase { Inactive, Repositioning, Spinning,
        Recovering };
    float NextBehaviorRandom();
    void ChooseIdleAction(const Vector3& playerPosition, float playerDistance);
    void BeginCruise(const Vector3& playerPosition);
    void UpdateCruise(float seconds, const Vector3& playerPosition);
    void UpdateFullBarrage(float seconds, const Vector3& playerPosition);
    void TurnChargeAim(float seconds, const Vector3& towardPlayer);
    int ResolvePlayerQuadrant(const Vector3& playerPosition);
    bool SelectCruiseTarget(const Vector3& playerPosition, int quadrant,
        int excludedCandidate = -1);
    void UpdateCrystals(float seconds, std::vector<BossAttackEvent>& attacks);
    bool BeginCrystalLaunch(bool spike);
    bool UpdateRocketDodge(float seconds, const Vector3& playerPosition,
        const BossPlayerThreat& threat, bool punchChargeBegan);
    bool BeginSpreadCounter(const Vector3& playerPosition);
    BossVisualPose CalculateTargetVisualPose() const;
    void UpdateVisualPose(float seconds);
    void InitializeNeedleVisual();
    void UpdateNeedleVisualAnchors();
    void TranslateNeedleVisual(const Vector3& movement);
    float NeedleWindupDuration() const;
    float NeedlePullbackProgress(std::size_t index) const;
    Vector3 GetNeedleComboTipPosition(std::size_t index) const;
    void UpdateDefeat(float seconds);
    void UpdateKnockback(float seconds);
    bool MoveWithinBattlefield(const Vector3& direction, float distance);

    BossCombatConfig config_;
    BossMode mode_ = BossMode::Entrance;
    BossNeedlePose needlePose_ = BossNeedlePose::ChargeForm;
    Vector3 position_{};
    Vector3 previousPosition_{};
    Vector3 chargeDirection_{0.0f, 0.0f, -1.0f};
    ChargePhase chargePhase_ = ChargePhase::Preparing;
    float chargePhaseTime_ = 0.0f;
    int chargeSequenceCount_ = 0;
    bool chargeTipHit_ = false;
    bool beganChargeThisStep_ = false;
    bool chargeBodyContact_ = false;
    bool chargeDashingThisStep_ = false;
    std::uint64_t chargeTipAttackId_ = 0;
    std::uint64_t chargeBodyAttackId_ = 0;
    float modeTime_ = 0.0f;
    float specialReleaseModeTime_ = -1.0f;
    float barrageRingRadius_ = 0.0f;
    bool barrageFollowup_ = false;
    float barrageRingExitTime_ = -1.0f;
    BarragePhase barragePhase_ = BarragePhase::TurningUp;
    float barragePhaseTime_ = 0.0f;
    float barragePitch_ = 0.0f;
    float barrageShotTimer_ = 0.0f;
    float barrageEntryYaw_ = 0.0f;
    float barrageTargetYaw_ = 0.0f;
    float barrageEntryPitch_ = 0.0f;
    std::array<BossPartPose, 3> barrageEntryCones_{};
    Vector3 barrageEntryCoreRotation_{};
    std::array<BossPartPose, 3> barrageExitCones_{};
    Vector3 barrageExitCoreRotation_{};
    bool entranceRecovering_ = false;
    float entranceRecoveryTime_ = 0.0f;
    float attackTimer_ = 0.0f;
    int hitPoints_ = 0;
    float coreHitFlashRemaining_ = 0.0f;
    Vector3 knockbackDirection_{0.0f, 0.0f, 1.0f};
    float knockbackInitialSpeed_ = 0.0f;
    float knockbackRemaining_ = 0.0f;
    float knockbackDuration_ = 0.0f;
    float staggerRemaining_ = 0.0f;
    float ultimateRecoveryTime_ = 0.0f;
    float ultimateRecoveryStartY_ = 0.0f;
    float ultimateRecoveryStartPitch_ = 0.0f;
    Vector3 ultimateRecoveryStartRotation_{};
    std::uint32_t behaviorRandomState_ = 0x6d2b79f5u;
    BossMode lastIdleAction_ = BossMode::Entrance;
    float boxerCooldown_ = 0.0f;
    float chargeCooldown_ = 0.0f;
    float cruiseCooldown_ = 0.0f;
    CruisePhase cruisePhase_ = CruisePhase::TakingOff;
    Vector3 cruiseTarget_{};
    float cruiseFlightTime_ = 0.0f;
    int lastCruiseCandidate_ = -1;
    int cruiseTargetCandidate_ = -1;
    int cruiseTargetQuadrant_ = 0;
    int lastPlayerQuadrant_ = -1;
    int cruiseRetargetCount_ = 0;
    std::uint64_t nextAttackId_ = 1;
    Vector3 strikePrevious_{};
    int strikeIndex_ = 0;
    float strikeTime_ = 0.0f;
    BoxerPhase boxerPhase_ = BoxerPhase::Approaching;
    float boxerPhaseTime_ = 0.0f;
    int boxerNeedleIndex_ = -1;
    Vector3 boxerVisualStart_{};
    Vector3 boxerVisualPullback_{};
    Vector3 boxerVisualTarget_{};
    Vector3 boxerVisualDirection_{};
    float boxerEntryDashDistance_ = 0.0f;
    float boxerClosingStepCooldown_ = 0.0f;
    float boxerOrbitSide_ = 1.0f;
    float boxerPunchDodgeTimer_ = 0.0f;
    bool boxerPunchDodgePending_ = false;
    std::array<bool, 2> wasPlayerPunchCharged_{};
    bool usedBoxerEntryDash_ = false;
    bool boxerCombatStarted_ = false;
    Vector3 boxerEntryDirection_{};
    bool needleDashComplete_ = false;
    bool needleDashDirectionLocked_ = false;
    float needleDashRemaining_ = 0.0f;
    bool needleVisualInitialized_ = false;
    std::array<BossPartPose, 3> needleEntryCones_{};
    Vector3 needleVisualDirection_{};
    Vector3 needleVisualTarget_{};
    std::array<Vector3, 3> needleVisualLocalStart_{};
    std::array<Vector3, 3> needleVisualLocalRotation_{};
    std::array<Vector3, 3> needleVisualStart_{};
    std::array<Vector3, 3> needleVisualPullback_{};
    std::array<Vector3, 3> needleVisualCurrent_{};
    bool needleFirstHit_ = false;
    std::uint64_t needleFirstAttackId_ = 0;
    float needleImpactTime_ = 0.0f;
    std::uint64_t needleImpactAttackId_ = 0;
    std::uint64_t activeAttackId_ = 0;
    std::array<BossCrystalSlot, 6> spikeSlots_{};
    std::array<BossCrystalSlot, 4> cubeSlots_{};
    std::size_t nextSpikeSlot_ = 0;
    std::size_t nextCubeSlot_ = 0;
    std::uint32_t spikeShotSequence_ = 0;
    std::uint32_t cubeShotSequence_ = 0;
    float crystalAngle_ = 0.0f;
    int attackCount_ = 0;
    bool attackRegistered_ = false;
    bool needleComboPending_ = false;
    bool needleComboUsed_ = false;
    float needleComboRepeatCheckTimer_ = 0.0f;
    std::uint32_t needleComboRandomState_ = 0x9e3779b9u;
    bool fullBarragePending_ = false;
    bool fullBarrageUsed_ = false;
    bool fullBarrageDamageLocked_ = false;
    float idleStrafeTimer_ = 0.0f;
    float idleStrafeSide_ = 1.0f;
    float spreadPressureTimer_ = 0.0f;
    float spreadCooldown_ = 0.0f;
    float spreadRepositionCooldown_ = 0.0f;
    float spreadHitPressureTimer_ = 0.0f;
    int spreadHitPressureCount_ = 0;
    SpreadCounterPhase spreadCounterPhase_ = SpreadCounterPhase::Inactive;
    float spreadCounterTime_ = 0.0f;
    Vector3 spreadCounterDirection_{};
    bool spreadPressureArmed_ = false;
    const char* spreadTriggerName_ = "practice";
    float crystalSpikeTimer_ = 0.0f;
    float crystalCubeTimer_ = 0.0f;
    std::array<float, 2> chargedRocketAimTimers_{};
    std::array<bool, 2> evaluatedChargedRocketAim_{};
    float rocketDodgeTimer_ = 0.0f;
    float rocketDodgeCooldown_ = 0.0f;
    float boxerRocketDodgeCooldown_ = 0.0f;
    float rocketDodgeSpeed_ = 0.0f;
    bool beganRocketDodgeThisStep_ = false;
    bool beganCrystalLaunchThisStep_ = false;
    bool beganStrikeThisStep_ = false;
    bool beganNeedleDashThisStep_ = false;
    Vector3 lastPlayerPosition_{};
    Vector3 defeatVelocity_{};
    Vector3 defeatRotation_{};
    float defeatStartPitch_ = 0.0f;
    Vector3 defeatSmallExplosionPosition_{};
    DefeatPhase defeatPhase_ = DefeatPhase::Airborne;
    float defeatPhaseTime_ = 0.0f;
    float defeatSmallExplosionTime_ = 0.0f;
    unsigned int defeatSmallExplosionCount_ = 0;
    bool emittedDefeatSmallExplosionThisStep_ = false;
    float visualYaw_ = 0.0f;
    std::array<BossPartPose, 3> visualCones_{};
    std::array<BossPartPose, 3> spreadStartCones_{};
    Vector3 visualCoreRotation_{};
    BossVisualPose previousVisualPose_{};
    float battlefieldMinimumZ_ = -16.0f;
};
