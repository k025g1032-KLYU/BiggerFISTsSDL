#pragma once

#include "Gameplay/Tutorial/TutorialSession.h"

class TutorialIntroPresentation {
public:
    static constexpr int kRadioBeepTicks = 33;
    static constexpr int kPresentationTicks = 210;
    static constexpr int kDurationTicks = kRadioBeepTicks + kPresentationTicks;
    static constexpr int kBaseTurnEndTick = 48;
    static constexpr int kRiseStartTick = 48;
    static constexpr int kRiseEndTick = 150;
    static constexpr int kShieldEndTick = 195;

    void Start();
    void Reset();
    void Update();
    void ShowPersonnelCue(TutorialStep step);
    void HidePersonnelCue() { personnelTick_ = -1; }

    bool IsActive() const { return active_; }
    bool IsCommunicationVisible() const;
    int GetIntroTick() const { return introTick_; }
    bool IsIntroVoiceActive() const { return active_ && introTick_ >= kRadioBeepTicks; }
    float GetBaseFacingProgress() const;
    float GetGeneratorRise() const;
    float GetShieldOpacity() const;
    float GetCommunicationOpacity() const;
    const char* GetSubtitleLine1() const;
    const char* GetSubtitleLine2() const;

private:
    bool active_ = false;
    int introTick_ = 0;
    int personnelTick_ = -1;
    TutorialStep personnelStep_ = TutorialStep::VisualLink;
};
