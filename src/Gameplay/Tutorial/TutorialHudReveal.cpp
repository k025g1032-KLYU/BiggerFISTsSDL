#include "Gameplay/Tutorial/TutorialHudReveal.h"

#include "Gameplay/Cockpit/CockpitPresentation.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr int Index(TutorialHudGroup group) {
    return static_cast<int>(group);
}
}

HudRevealTimeline::HudRevealTimeline(int holdTicks, int moveTicks)
    : holdTicks_(holdTicks), moveTicks_(moveTicks) {
    Reset();
}

void HudRevealTimeline::Reset() { ages_.fill(-1); }

void HudRevealTimeline::CompleteAll() {
    ages_.fill(holdTicks_ + moveTicks_);
}

void HudRevealTimeline::Advance() {
    for (int& age : ages_)
        if (age >= 0) age = std::min(age + 1, holdTicks_ + moveTicks_);
}

void HudRevealTimeline::Begin(TutorialHudGroup group) {
    int& age = ages_[Index(group)];
    if (age < 0) age = 0;
}

int HudRevealTimeline::GetAge(TutorialHudGroup group) const {
    return ages_[Index(group)];
}

void HudRevealTimeline::SetTiming(int holdTicks, int moveTicks) {
    holdTicks_ = std::max(0, holdTicks);
    moveTicks_ = std::max(1, moveTicks);
}

bool HudRevealTimeline::IsVisible(TutorialHudGroup group) const {
    return GetAge(group) >= 0;
}

float HudRevealTimeline::GetTravelProgress(TutorialHudGroup group) const {
    const int age = GetAge(group);
    if (age <= holdTicks_) return 0.0f;
    const float t = std::clamp(static_cast<float>(age - holdTicks_) /
        moveTicks_, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

TutorialHudReveal::TutorialHudReveal()
    : HudRevealTimeline(kHoldTicks, kMoveTicks) {}

void TutorialHudReveal::Update(bool baseShieldStarting,
    bool cockpitConnected, TutorialStep step) {
    Advance();
    if (baseShieldStarting) Begin(TutorialHudGroup::Base);
    if (cockpitConnected) Begin(TutorialHudGroup::Armor);
    if (step >= TutorialStep::Punch) {
        Begin(TutorialHudGroup::LeftArm);
        if (GetAge(TutorialHudGroup::LeftArm) >= kRightArmDelayTicks)
            Begin(TutorialHudGroup::RightArm);
    }
    if (step >= TutorialStep::Defense) Begin(TutorialHudGroup::Shield);
    if (step >= TutorialStep::Dodge) Begin(TutorialHudGroup::Dodge);
}

CockpitHudReveal::CockpitHudReveal()
    : HudRevealTimeline(kHoldTicks, kMoveTicks) {
    CompleteAll();
}

void CockpitHudReveal::StartStartup() {
    SetTiming(kHoldTicks, kMoveTicks);
    Reset();
    queued_.fill(false);
    queueSize_ = nextQueued_ = 0;
    tick_ = 0;
    lastStartTick_ = -kGroupIntervalTicks;
    groupIntervalTicks_ = kGroupIntervalTicks;
    rebootWindowStarted_ = false;
}

void CockpitHudReveal::Queue(TutorialHudGroup group) {
    const int index = Index(group);
    if (!queued_[index]) {
        queued_[index] = true;
        queue_[queueSize_++] = group;
    }
}

void CockpitHudReveal::StartNext() {
    if (nextQueued_ < queueSize_ &&
        tick_ - lastStartTick_ >= groupIntervalTicks_) {
        Begin(queue_[nextQueued_++]);
        lastStartTick_ = tick_;
    }
}

void CockpitHudReveal::UpdateStartup(const CockpitHudVisibility& visibility) {
    Advance();
    if (visibility.base) Queue(TutorialHudGroup::Base);
    if (visibility.armor) Queue(TutorialHudGroup::Armor);
    if (visibility.shield) Queue(TutorialHudGroup::Shield);
    if (visibility.dodge) Queue(TutorialHudGroup::Dodge);
    if (visibility.leftArm) Queue(TutorialHudGroup::LeftArm);
    if (visibility.rightArm) Queue(TutorialHudGroup::RightArm);
    StartNext();
    ++tick_;
}

void CockpitHudReveal::StartReboot() {
    StartStartup();
}

void CockpitHudReveal::UpdateReboot(float remainingSeconds) {
    if (!std::isfinite(remainingSeconds) || remainingSeconds > 1.0f)
        return;
    if (!rebootWindowStarted_) {
        rebootWindowStarted_ = true;
        const int availableTicks = std::max(0, static_cast<int>(
            std::floor(std::max(0.0f, remainingSeconds) * 60.0f + 0.001f)));
        if (availableTicks <= 1) {
            CompleteAll();
            return;
        }
        const int totalTicks = std::min(kHoldTicks + kMoveTicks,
            availableTicks - 1);
        const int holdTicks = std::min(kHoldTicks, totalTicks - 1);
        SetTiming(holdTicks, totalTicks - holdTicks);
        groupIntervalTicks_ = std::min(kGroupIntervalTicks,
            (availableTicks - 1 - totalTicks) / 5);
        lastStartTick_ = -groupIntervalTicks_;
        for (const TutorialHudGroup group : {TutorialHudGroup::Base,
                TutorialHudGroup::Armor, TutorialHudGroup::Shield,
                TutorialHudGroup::LeftArm, TutorialHudGroup::RightArm,
                TutorialHudGroup::Dodge})
            Queue(group);
    }
    Advance();
    StartNext();
    ++tick_;
}

void CockpitHudReveal::Finish() {
    SetTiming(kHoldTicks, kMoveTicks);
    CompleteAll();
}
