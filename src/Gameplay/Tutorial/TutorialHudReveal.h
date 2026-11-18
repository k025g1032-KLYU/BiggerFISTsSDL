#pragma once

#include "Gameplay/Tutorial/TutorialSession.h"

#include <array>

enum class TutorialHudGroup { Base, Armor, LeftArm, RightArm, Shield, Dodge, Count };

class TutorialHudReveal {
public:
    static constexpr int kHoldTicks = 15;
    static constexpr int kMoveTicks = 36;
    static constexpr int kRightArmDelayTicks = 12;

    TutorialHudReveal();
    void Reset();
    void CompleteAll();
    void Update(bool baseShieldStarting, bool cockpitConnected,
        TutorialStep step);
    bool IsVisible(TutorialHudGroup group) const;
    float GetTravelProgress(TutorialHudGroup group) const;

private:
    static constexpr int kCompleteTicks = kHoldTicks + kMoveTicks;
    std::array<int, static_cast<int>(TutorialHudGroup::Count)> ages_{};
};
