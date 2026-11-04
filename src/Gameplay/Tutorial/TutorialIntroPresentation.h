#pragma once

#include "Gameplay/Tutorial/TutorialSession.h"

class TutorialIntroPresentation {
public:
    static constexpr int kRadioBeepTicks = TutorialSession::kRadioBeepTicks;
    static constexpr int kConnectVoiceTicks = 378;
    static constexpr int kBaseVoiceTicks = 316;
    static constexpr int kShieldVoiceTicks = 411;
    static constexpr int kBaseVoiceStartTick = kRadioBeepTicks + kConnectVoiceTicks;
    static constexpr int kShieldVoiceStartTick = kBaseVoiceStartTick + kBaseVoiceTicks;
    static constexpr int kDurationTicks = kShieldVoiceStartTick + kShieldVoiceTicks;
    static constexpr int kBaseTurnEndTick = kBaseVoiceStartTick + 48;
    static constexpr int kRiseStartTick = kShieldVoiceStartTick;
    static constexpr int kRiseEndTick = kRiseStartTick + 180;
    static constexpr int kShieldEndTick = kRiseEndTick + 120;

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
    const char* GetSubtitleLine3() const;

private:
    bool active_ = false;
    int introTick_ = 0;
    int personnelTick_ = -1;
    int personnelDurationTicks_ = 0;
    TutorialStep personnelStep_ = TutorialStep::VisualLink;
};
