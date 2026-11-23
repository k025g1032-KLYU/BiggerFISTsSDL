#pragma once

#include "Gameplay/Tutorial/TutorialSession.h"

#include <array>
#include <cstddef>

enum class TutorialHudGroup { Base, Armor, LeftArm, RightArm, Shield, Dodge, Count };

struct CockpitHudVisibility;

class HudRevealTimeline {
public:
    HudRevealTimeline(int holdTicks, int moveTicks);
    void Reset();
    void CompleteAll();
    bool IsVisible(TutorialHudGroup group) const;
    float GetTravelProgress(TutorialHudGroup group) const;

protected:
    void Advance();
    void Begin(TutorialHudGroup group);
    int GetAge(TutorialHudGroup group) const;
    void SetTiming(int holdTicks, int moveTicks);

private:
    std::array<int, static_cast<int>(TutorialHudGroup::Count)> ages_{};
    int holdTicks_ = 0;
    int moveTicks_ = 1;
};

class TutorialHudReveal : public HudRevealTimeline {
public:
    static constexpr int kHoldTicks = 15;
    static constexpr int kMoveTicks = 36;
    static constexpr int kRightArmDelayTicks = 12;

    TutorialHudReveal();
    void Update(bool baseShieldStarting, bool cockpitConnected,
        TutorialStep step);
};

class CockpitHudReveal : public HudRevealTimeline {
public:
    static constexpr int kHoldTicks = 6;
    static constexpr int kMoveTicks = 18;
    static constexpr int kGroupIntervalTicks = 6;

    CockpitHudReveal();
    void StartStartup();
    void UpdateStartup(const CockpitHudVisibility& visibility);
    void StartReboot();
    void UpdateReboot(float remainingSeconds);
    void Finish();

private:
    void Queue(TutorialHudGroup group);
    void StartNext();
    std::array<TutorialHudGroup, static_cast<int>(TutorialHudGroup::Count)> queue_{};
    std::array<bool, static_cast<int>(TutorialHudGroup::Count)> queued_{};
    std::size_t queueSize_ = 0;
    std::size_t nextQueued_ = 0;
    int tick_ = 0;
    int lastStartTick_ = -kGroupIntervalTicks;
    int groupIntervalTicks_ = kGroupIntervalTicks;
    bool rebootWindowStarted_ = false;
};
