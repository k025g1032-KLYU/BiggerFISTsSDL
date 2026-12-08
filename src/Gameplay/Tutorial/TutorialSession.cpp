#include "Gameplay/Tutorial/TutorialSession.h"

#include <algorithm>
#include <cmath>

const char* TutorialSession::StageVoicePath(TutorialStep step) {
    switch (step) {
    case TutorialStep::VisualLink: return "visual_link.wav";
    case TutorialStep::Mobility: return "mobility.wav";
    case TutorialStep::Punch: return "punch.wav";
    case TutorialStep::RocketPunch: return "rocket_punch.wav";
    case TutorialStep::Defense: return "defense.wav";
    case TutorialStep::Dodge: return "dodge.wav";
    case TutorialStep::Complete: return "free_practice.wav";
    }
    return nullptr;
}

int TutorialSession::StageVoiceDurationTicks(TutorialStep step) {
    switch (step) {
    case TutorialStep::VisualLink: return 372;
    case TutorialStep::Mobility: return 375;
    case TutorialStep::Punch: return 363;
    case TutorialStep::RocketPunch: return 425;
    case TutorialStep::Defense: return 301;
    case TutorialStep::Dodge: return 298;
    case TutorialStep::Complete: return 864;
    }
    return 0;
}

void TutorialSession::Start(const TutorialObservation& player,
    bool playInitialPersonnel) {
    *this = {};
    previousYaw_ = player.cameraYaw;
    previousPitch_ = player.cameraPitch;
    previousPosition_ = player.playerPosition;
    wasCameraDriving_ = player.cameraDriving;
    gate_ = 0.5f;
    reminderRemaining_ = 12.0f;
    cue_ = playInitialPersonnel
        ? TutorialVoiceCue{StageVoicePath(step_), TutorialVoiceCueType::Stage}
        : TutorialVoiceCue{};
}

GameInput TutorialSession::FilterInput(GameInput input) const {
    if (IsComplete()) return input;
    if (step_ == TutorialStep::VisualLink) {
        input.moveX = input.moveY = 0.0f;
        input.leftPunchKeyDown = input.rightPunchKeyDown = false;
        input.leftMouseDown = input.rightMouseDown = false;
        input.allowRocketCharge = false;
        input.dodge = {};
        if (lookAngle_ < 1.5707963f) input.switchView = {};
    } else if (step_ == TutorialStep::Mobility) {
        input.leftPunchKeyDown = input.rightPunchKeyDown = false;
        input.leftMouseDown = input.rightMouseDown = false;
        input.allowRocketCharge = false;
        input.dodge = {};
    } else if (step_ == TutorialStep::Punch) {
        input.allowRocketCharge = false;
        input.dodge = {};
    } else if (step_ == TutorialStep::RocketPunch) {
        input.dodge = {};
    } else if (step_ == TutorialStep::Defense) {
        input.moveX = input.moveY = 0.0f;
        input.leftPunchKeyDown = input.rightPunchKeyDown = false;
        input.leftMouseDown = input.rightMouseDown = false;
        input.leftGamepadRocketDown = input.rightGamepadRocketDown = false;
        input.allowRocketCharge = false;
        input.dodge = {};
    }
    return input;
}

void TutorialSession::CompleteStep() {
    if (confirmationPending_) return;
    confirmation_ = 0.6f;
    confirmationPending_ = true;
    reminderRemaining_ = 12.0f;
    switch (step_) {
    case TutorialStep::VisualLink: cue_ = {"system/system_visual_link_pass.wav", TutorialVoiceCueType::System}; break;
    case TutorialStep::Mobility: cue_ = {"system/system_mobility_pass.wav", TutorialVoiceCueType::System}; break;
    case TutorialStep::Punch: cue_ = {"system/system_punch_pass.wav", TutorialVoiceCueType::System}; break;
    case TutorialStep::RocketPunch: cue_ = {"system/system_rocket_pass.wav", TutorialVoiceCueType::System}; break;
    case TutorialStep::Defense: cue_ = {"system/system_defense_pass.wav", TutorialVoiceCueType::System}; break;
    case TutorialStep::Dodge: cue_ = {"system/system_dodge_pass.wav", TutorialVoiceCueType::System}; break;
    case TutorialStep::Complete: break;
    }
}

void TutorialSession::Advance() {
    switch (step_) {
    case TutorialStep::VisualLink: step_ = TutorialStep::Mobility; break;
    case TutorialStep::Mobility: step_ = TutorialStep::Punch; break;
    case TutorialStep::Punch: step_ = TutorialStep::RocketPunch; break;
    case TutorialStep::RocketPunch: step_ = TutorialStep::Defense; break;
    case TutorialStep::Defense: step_ = TutorialStep::Dodge; break;
    case TutorialStep::Dodge: step_ = TutorialStep::Complete;
        freePracticeCaptionRemaining_ = 10.0f;
        cue_ = {"system/system_all_green.wav", TutorialVoiceCueType::System}; break;
    case TutorialStep::Complete: break;
    }
    gate_ = 0.5f;
    reminderRemaining_ = 12.0f;
    confirmation_ = 0.0f;
    confirmationPending_ = false;
    lookAngle_ = moveDistance_ = 0.0f;
    leftHit_ = rightHit_ = false;
    dodgePerformed_ = false;
    defenseInstructionTicksRemaining_ = step_ == TutorialStep::Defense
        ? kRadioBeepTicks + StageVoiceDurationTicks(step_) : 0;
    defenseInstructionComplete_ = false;
    if (step_ != TutorialStep::Complete)
        cue_ = {StageVoicePath(step_), TutorialVoiceCueType::Stage};
}

void TutorialSession::Update(float seconds, const GameInput& input,
    const TutorialObservation& player, bool systemVoicePlaying,
    bool anyVoicePlaying) {
    if (IsComplete()) freePracticeCaptionRemaining_ =
        std::max(0.0f, freePracticeCaptionRemaining_ - seconds);
    gate_ = std::max(0.0f, gate_ - seconds);
    const float yaw = player.cameraYaw;
    const float pitch = player.cameraPitch;
    const Vector3 position = player.playerPosition;
    if (step_ != TutorialStep::Mobility ||
        (wasCameraDriving_ && player.cameraDriving)) {
        lookAngle_ += std::abs(std::remainder(yaw - previousYaw_, 6.2831853f)) +
            std::abs(pitch - previousPitch_);
        moveDistance_ += std::hypot(position.x - previousPosition_.x,
            position.z - previousPosition_.z);
    }
    previousYaw_ = yaw;
    previousPitch_ = pitch;
    previousPosition_ = position;
    wasCameraDriving_ = player.cameraDriving;
    if (step_ == TutorialStep::VisualLink && lookAngle_ >= 1.5707963f &&
        input.switchView.pressed)
        cockpitAlignmentPending_ = true;
    if (step_ == TutorialStep::Dodge)
        dodgePerformed_ |= player.dodgeStarted;
    if (step_ == TutorialStep::Defense && !defenseInstructionComplete_) {
        defenseInstructionTicksRemaining_ =
            std::max(0, defenseInstructionTicksRemaining_ - 1);
        if (defenseInstructionTicksRemaining_ == 0 && !anyVoicePlaying)
            defenseInstructionComplete_ = true;
    }
    if (confirmationPending_) {
        confirmation_ = std::max(0.0f, confirmation_ - seconds);
        if (confirmation_ <= 0.0f && !systemVoicePlaying) Advance();
        return;
    }
    if (gate_ > 0.0f || IsComplete()) return;
    if (!anyVoicePlaying) {
        reminderRemaining_ = std::max(0.0f, reminderRemaining_ - seconds);
        if (reminderRemaining_ <= 0.0f) {
            cue_ = {StageVoicePath(step_), TutorialVoiceCueType::Reminder};
            reminderRemaining_ = 12.0f;
        }
    }
    switch (step_) {
    case TutorialStep::VisualLink:
        if (cockpitAlignmentPending_ && player.cameraDriving) {
            cockpitConnected_ = true;
            CompleteStep();
        }
        break;
    case TutorialStep::Mobility:
        if (player.cameraDriving && moveDistance_ >= 5.0f &&
            lookAngle_ >= 0.5235988f) CompleteStep();
        break;
    case TutorialStep::Punch:
    case TutorialStep::RocketPunch:
        leftHit_ |= step_ == TutorialStep::Punch ? player.leftPunchHit : player.leftRocketHit;
        rightHit_ |= step_ == TutorialStep::Punch ? player.rightPunchHit : player.rightRocketHit;
        if (leftHit_ && rightHit_ && (step_ == TutorialStep::Punch ||
            (!player.leftFistAway && !player.rightFistAway))) {
            CompleteStep();
        }
        break;
    case TutorialStep::Defense:
        if (player.shieldAbsorbed) CompleteStep();
        break;
    case TutorialStep::Dodge:
        if (dodgePerformed_) CompleteStep();
        break;
    case TutorialStep::Complete: break;
    }
}

void TutorialSession::SkipToFreePractice() {
    step_ = TutorialStep::Complete;
    confirmation_ = gate_ = 0.0f;
    confirmationPending_ = false;
    cockpitConnected_ = true;
    cockpitAlignmentPending_ = false;
    defenseInstructionTicksRemaining_ = 0;
    defenseInstructionComplete_ = false;
    freePracticeCaptionRemaining_ = 10.0f;
    cue_ = {"system/system_all_green.wav", TutorialVoiceCueType::System};
}

bool TutorialSession::ShouldShowTargets() const {
    return step_ == TutorialStep::Punch || step_ == TutorialStep::RocketPunch ||
        IsComplete();
}

int TutorialSession::GetStepNumber() const {
    return std::min(6, static_cast<int>(step_) + 1);
}

const char* TutorialSession::GetTitle() const {
    switch (step_) {
    case TutorialStep::VisualLink: return "VISUAL LINK CHECK";
    case TutorialStep::Mobility: return "COCKPIT MOBILITY CONTROL TEST";
    case TutorialStep::Punch: return "LEFT / RIGHT PUNCH TEST";
    case TutorialStep::RocketPunch: return "LEFT / RIGHT ROCKET ARM TEST";
    case TutorialStep::Defense: return "DEFENSE RESPONSE TEST";
    case TutorialStep::Dodge: return "EVASION THRUSTER TEST";
    case TutorialStep::Complete: return "VERIFICATION COMPLETE";
    }
    return "";
}

const char* TutorialSession::GetInstruction() const {
    if (confirmationPending_) return "RESPONSE CONFIRMED / CHECK PASSED";
    switch (step_) {
    case TutorialStep::VisualLink: return lookAngle_ >= 1.5707963f
        ? "PRESS [V] / [R3] TO CONNECT COCKPIT VIEW" : "MOVE MOUSE / RIGHT STICK TO SCAN";
    case TutorialStep::Mobility: return "WASD / LEFT STICK: MOVE; MOUSE / RIGHT STICK: LOOK";
    case TutorialStep::Punch: return "SHIFT + LMB / RMB OR TRIGGERS: HIT BOTH TARGETS";
    case TutorialStep::RocketPunch: return "LMB / RMB OR SHOULDERS: HIT BOTH TARGETS";
    case TutorialStep::Defense: return "HOLD POSITION. WATCH THE SHIELD ABSORB THE HIT.";
    case TutorialStep::Dodge: return "SPACE / A: DODGE";
    case TutorialStep::Complete: return "SYSTEM ALL GREEN - ENTER / START TO CONTINUE";
    }
    return "";
}

TutorialVoiceCue TutorialSession::ConsumeVoiceCue() {
    const TutorialVoiceCue result = cue_;
    cue_ = {};
    return result;
}
