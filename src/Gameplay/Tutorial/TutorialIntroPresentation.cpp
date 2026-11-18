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
    personnelDurationTicks_ = 0;
}

void TutorialIntroPresentation::Update() {
    if (active_) {
        introTick_ = std::min(introTick_ + 1, kDurationTicks);
        if (introTick_ == kDurationTicks) active_ = false;
    } else if (personnelTick_ >= 0) {
        ++personnelTick_;
        if (personnelTick_ >= personnelDurationTicks_) personnelTick_ = -1;
    }
}

void TutorialIntroPresentation::ShowPersonnelCue(TutorialStep step) {
    if (active_) return;
    personnelStep_ = step;
    personnelTick_ = 0;
    personnelDurationTicks_ = TutorialSession::StageVoiceDurationTicks(step) + 12;
}

bool TutorialIntroPresentation::IsCommunicationVisible() const {
    return active_ || personnelTick_ >= 0;
}

float TutorialIntroPresentation::GetBaseFacingProgress() const {
    return SmoothProgress(introTick_, kBaseVoiceStartTick, kBaseTurnEndTick);
}

float TutorialIntroPresentation::GetGeneratorRise() const {
    return active_ ? SmoothProgress(introTick_, kRiseStartTick,
        kRiseEndTick) : 1.0f;
}

float TutorialIntroPresentation::GetShieldOpacity() const {
    return active_ ? SmoothProgress(introTick_, kRiseEndTick,
        kShieldEndTick) : 1.0f;
}

float TutorialIntroPresentation::GetCommunicationOpacity() const {
    if (active_) return std::min(1.0f, introTick_ / 12.0f);
    if (personnelTick_ < 0) return 0.0f;
    return std::min({1.0f, personnelTick_ / 12.0f,
        (personnelDurationTicks_ - personnelTick_) / 12.0f});
}

const char* TutorialIntroPresentation::GetSubtitleLine1() const {
    if (active_) {
        if (!IsIntroVoiceActive()) return "";
        if (introTick_ < kBaseVoiceStartTick) return "ARSENAL CHIEF HERE.";
        if (introTick_ < kShieldVoiceStartTick) return "THAT IS THE BASE.";
        return "THE GENERATOR POWERS";
    }
    switch (personnelStep_) {
    case TutorialStep::VisualLink: return "SCAN YOUR SURROUNDINGS.";
    case TutorialStep::Mobility: return "MOVE THE UNIT.";
    case TutorialStep::Punch: return "THE ARMS WORK INDEPENDENTLY.";
    case TutorialStep::RocketPunch: return "NEXT, ROCKET PUNCH.";
    case TutorialStep::Defense: return "HOLD POSITION.";
    case TutorialStep::Dodge: return "LAST CHECK: DODGE BOOST.";
    case TutorialStep::Complete: return "THE UNIT IS READY.";
    }
    return "";
}

const char* TutorialIntroPresentation::GetSubtitleLine2() const {
    if (active_) {
        if (!IsIntroVoiceActive()) return "";
        if (introTick_ < kBaseVoiceStartTick)
            return "BEGINNING FINAL SYSTEM CHECKS.";
        if (introTick_ < kShieldVoiceStartTick)
            return "YOUR JOB IS TO DEFEND IT.";
        return "THE BASE SHIELD.";
    }
    switch (personnelStep_) {
    case TutorialStep::VisualLink: return "THEN CONNECT THE COCKPIT VIEW.";
    case TutorialStep::Mobility: return "CHECK YOUR VIEW CONTROLS TOO.";
    case TutorialStep::Punch: return "HIT THE TARGETS WITH BOTH FISTS.";
    case TutorialStep::RocketPunch: return "LAUNCH BOTH FISTS AND WATCH";
    case TutorialStep::Defense: return "TRAINING MISSILE INBOUND.";
    case TutorialStep::Dodge: return "ACTIVATE IT AND FEEL";
    case TutorialStep::Complete: return "WE HAVE SPARE TARGETS,";
    }
    return "";
}

const char* TutorialIntroPresentation::GetSubtitleLine3() const {
    if (active_) {
        if (!IsIntroVoiceActive()) return "";
        if (introTick_ < kBaseVoiceStartTick) return "DO YOU READ ME?";
        if (introTick_ < kShieldVoiceStartTick) return "";
        return "SYSTEM CHECK... ALL CLEAR.";
    }
    switch (personnelStep_) {
    case TutorialStep::RocketPunch: return "THEM RETURN.";
    case TutorialStep::Defense: return "WATCH THE SHIELD ABSORB IT.";
    case TutorialStep::Dodge: return "THE RESPONSE.";
    case TutorialStep::Complete: return "SO GO AHEAD AND PRACTICE.";
    default: return "";
    }
}
