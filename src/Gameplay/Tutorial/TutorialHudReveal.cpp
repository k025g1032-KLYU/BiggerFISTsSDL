#include "Gameplay/Tutorial/TutorialHudReveal.h"

#include <algorithm>

namespace {
constexpr int Index(TutorialHudGroup group) {
    return static_cast<int>(group);
}
}

TutorialHudReveal::TutorialHudReveal() { Reset(); }

void TutorialHudReveal::Reset() { ages_.fill(-1); }

void TutorialHudReveal::CompleteAll() { ages_.fill(kCompleteTicks); }

void TutorialHudReveal::Update(bool baseShieldStarting,
    bool cockpitConnected, TutorialStep step) {
    for (int& age : ages_)
        if (age >= 0) age = std::min(age + 1, kCompleteTicks);

    const auto begin = [&](TutorialHudGroup group, bool enabled) {
        int& age = ages_[Index(group)];
        if (enabled && age < 0) age = 0;
    };
    begin(TutorialHudGroup::Base, baseShieldStarting);
    begin(TutorialHudGroup::Armor, cockpitConnected);
    const bool armsEnabled = step >= TutorialStep::Punch;
    begin(TutorialHudGroup::LeftArm, armsEnabled);
    begin(TutorialHudGroup::RightArm, armsEnabled &&
        ages_[Index(TutorialHudGroup::LeftArm)] >= kRightArmDelayTicks);
    begin(TutorialHudGroup::Shield,
        step >= TutorialStep::Defense);
    begin(TutorialHudGroup::Dodge,
        step >= TutorialStep::Dodge);
}

bool TutorialHudReveal::IsVisible(TutorialHudGroup group) const {
    return ages_[Index(group)] >= 0;
}

float TutorialHudReveal::GetTravelProgress(TutorialHudGroup group) const {
    const int age = ages_[Index(group)];
    if (age <= kHoldTicks) return 0.0f;
    const float t = std::clamp(static_cast<float>(age - kHoldTicks) /
        kMoveTicks, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
