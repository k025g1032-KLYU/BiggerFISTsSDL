#include "Gameplay/Tutorial/TutorialIntroPresentation.h"

#include <algorithm>

namespace {
float SmoothProgress(int tick, int start, int end) {
    const float progress = std::clamp(static_cast<float>(tick - start) /
        static_cast<float>(end - start), 0.0f, 1.0f);
    return progress * progress * (3.0f - 2.0f * progress);
}
}

void TutorialIntroPresentation::Start() {
    Reset();
    active_ = true;
}

void TutorialIntroPresentation::Reset() {
    active_ = false;
    introTick_ = 0;
    personnelTick_ = -1;
}

void TutorialIntroPresentation::Update() {
    if (active_) {
        introTick_ = std::min(introTick_ + 1, kDurationTicks);
        if (introTick_ == kDurationTicks) active_ = false;
    } else if (personnelTick_ >= 0) {
        ++personnelTick_;
        if (personnelTick_ >= 183) personnelTick_ = -1;
    }
}

void TutorialIntroPresentation::ShowPersonnelCue(TutorialStep step) {
    if (active_) return;
    personnelStep_ = step;
    personnelTick_ = 0;
}

bool TutorialIntroPresentation::IsCommunicationVisible() const {
    return active_ || personnelTick_ >= 0;
}

float TutorialIntroPresentation::GetBaseFacingProgress() const {
    return SmoothProgress(introTick_ - kRadioBeepTicks, 0, kBaseTurnEndTick);
}

float TutorialIntroPresentation::GetGeneratorRise() const {
    return active_ ? SmoothProgress(introTick_ - kRadioBeepTicks, kRiseStartTick,
        kRiseEndTick) : 1.0f;
}

float TutorialIntroPresentation::GetShieldOpacity() const {
    return active_ ? SmoothProgress(introTick_ - kRadioBeepTicks, kRiseEndTick,
        kShieldEndTick) : 1.0f;
}

float TutorialIntroPresentation::GetCommunicationOpacity() const {
    if (active_) return std::min(1.0f, introTick_ / 12.0f);
    if (personnelTick_ < 0) return 0.0f;
    return std::min({1.0f, personnelTick_ / 12.0f,
        (183 - personnelTick_) / 12.0f});
}

const char* TutorialIntroPresentation::GetSubtitleLine1() const {
    if (active_) {
        if (!IsIntroVoiceActive()) return "";
        const int presentationTick = introTick_ - kRadioBeepTicks;
        if (presentationTick < 93) return "THIS IS THE BASE. DEFEND IT.";
        if (presentationTick < 171) return "THE GENERATOR POWERS";
        return "SHIELD ONLINE";
    }
    switch (personnelStep_) {
    case TutorialStep::VisualLink: return "SCAN YOUR SURROUNDINGS.";
    case TutorialStep::Mobility: return "MOVE AND LOOK AROUND.";
    case TutorialStep::Punch: return "CHARGE BOTH ARMS.";
    case TutorialStep::RocketPunch: return "FIRE BOTH ROCKET PUNCHES.";
    case TutorialStep::Defense: return "DEFEND AGAINST THE MISSILE.";
    case TutorialStep::Dodge: return "USE DODGE TO EVADE.";
    case TutorialStep::Complete: return "";
    }
    return "";
}

const char* TutorialIntroPresentation::GetSubtitleLine2() const {
    if (active_) return introTick_ - kRadioBeepTicks >= 93 &&
        introTick_ - kRadioBeepTicks < 171
        ? "ITS SHIELD." : "";
    switch (personnelStep_) {
    case TutorialStep::VisualLink: return "CONNECT THE COCKPIT VIEW.";
    case TutorialStep::Mobility: return "WASD / LEFT STICK: MOVE";
    case TutorialStep::Punch: return "STRIKE THE TARGETS.";
    case TutorialStep::RocketPunch: return "WAIT FOR THEIR RETURN.";
    case TutorialStep::Defense: return "SHIELD OR INTERCEPT.";
    case TutorialStep::Dodge: return "";
    case TutorialStep::Complete: return "";
    }
    return "";
}
