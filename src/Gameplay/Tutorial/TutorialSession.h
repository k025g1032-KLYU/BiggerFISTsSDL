#pragma once

#include "Input/GameInput.h"
#include "Math/MathTypes.h"

struct TutorialObservation {
    float cameraYaw = 0.0f;
    float cameraPitch = 0.0f;
    bool cameraDriving = true;
    Vector3 playerPosition{};
    bool leftPunchHit = false;
    bool rightPunchHit = false;
    bool leftRocketHit = false;
    bool rightRocketHit = false;
    bool leftFistAway = false;
    bool rightFistAway = false;
    bool playerHit = false;
    bool shieldAbsorbed = false;
    bool defenseIntercepted = false;
    bool dodgeStarted = false;
};

enum class TutorialStep { VisualLink, Mobility, Punch, RocketPunch, Defense, Dodge, Complete };

enum class TutorialVoiceCueType { Stage, Reminder, System };

struct TutorialVoiceCue {
    const char* path = nullptr;
    TutorialVoiceCueType type = TutorialVoiceCueType::System;
};

class TutorialSession {
public:
    static constexpr int kRadioBeepTicks = 33;
    static const char* StageVoicePath(TutorialStep step);
    static int StageVoiceDurationTicks(TutorialStep step);
    void Start(const TutorialObservation& player, bool playInitialPersonnel = true);
    GameInput FilterInput(GameInput input) const;
    void Update(float seconds, const GameInput& input,
        const TutorialObservation& player, bool systemVoicePlaying = false,
        bool anyVoicePlaying = false);
    void SkipToFreePractice();
    TutorialStep GetStep() const { return step_; }
    bool IsComplete() const { return step_ == TutorialStep::Complete; }
    bool IsCockpitConnected() const { return cockpitConnected_; }
    bool ShouldShowTargets() const;
    int GetStepNumber() const;
    const char* GetTitle() const;
    const char* GetInstruction() const;
    float GetLookAngle() const { return lookAngle_; }
    float GetMoveDistance() const { return moveDistance_; }
    bool HasLeftHit() const { return leftHit_; }
    bool HasRightHit() const { return rightHit_; }
    bool IsConfirming() const { return confirmationPending_; }
    bool IsAwaitingInput() const {
        return !IsComplete() && !confirmationPending_ && gate_ <= 0.0f;
    }
    bool IsDefenseInstructionComplete() const {
        return step_ == TutorialStep::Defense && defenseInstructionComplete_;
    }
    bool ShowFreePracticeCaption() const {
        return IsComplete() && freePracticeCaptionRemaining_ > 0.0f;
    }
    TutorialVoiceCue ConsumeVoiceCue();
private:
    void Advance();
    void CompleteStep();
    TutorialStep step_ = TutorialStep::VisualLink;
    float gate_ = 0.0f;
    float confirmation_ = 0.0f;
    bool confirmationPending_ = false;
    float lookAngle_ = 0.0f;
    float moveDistance_ = 0.0f;
    float freePracticeCaptionRemaining_ = 0.0f;
    float reminderRemaining_ = 12.0f;
    float previousYaw_ = 0.0f;
    float previousPitch_ = 0.0f;
    Vector3 previousPosition_{};
    bool wasCameraDriving_ = false;
    bool cockpitConnected_ = false;
    bool cockpitAlignmentPending_ = false;
    bool leftHit_ = false;
    bool rightHit_ = false;
    bool dodgePerformed_ = false;
    int defenseInstructionTicksRemaining_ = 0;
    bool defenseInstructionComplete_ = false;
    TutorialVoiceCue cue_{};
};
