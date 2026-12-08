#include "Gameplay/Tutorial/TutorialSession.h"

#include <cstdio>
#include <string_view>

namespace {
bool Check(bool condition, const char* description) {
    if (!condition) std::printf("FAIL: %s\n", description);
    return condition;
}
void Wait(TutorialSession& tutorial, TutorialObservation& observation,
    int steps = 80) {
    for (int index = 0; index < steps; ++index)
        tutorial.Update(1.0f / 60.0f, {}, observation);
}
}

int main() {
    bool success = true;
    TutorialObservation earlyLinkPlayer{};
    earlyLinkPlayer.cameraDriving = false;
    TutorialSession earlyLink;
    earlyLink.Start(earlyLinkPlayer);
    earlyLinkPlayer.cameraYaw = 1.6f;
    earlyLink.Update(1.0f / 60.0f, {}, earlyLinkPlayer);
    GameInput earlyConnect{};
    earlyConnect.switchView.pressed = true;
    const GameInput appliedConnect = earlyLink.FilterInput(earlyConnect);
    earlyLinkPlayer.cameraDriving = true;
    earlyLink.Update(1.0f / 60.0f, appliedConnect, earlyLinkPlayer);
    Wait(earlyLink, earlyLinkPlayer);
    success &= Check(earlyLink.IsCockpitConnected() &&
        earlyLink.GetStep() == TutorialStep::Mobility,
        "An early accepted Visual Link input is remembered until the step can pass");

    TutorialObservation player{};
    TutorialSession tutorial;
    tutorial.Start(player);
    TutorialVoiceCue voiceCue = tutorial.ConsumeVoiceCue();
    success &= Check(voiceCue.path != nullptr &&
        std::string_view(voiceCue.path) == "visual_link.wav" &&
        voiceCue.type == TutorialVoiceCueType::Stage,
        "initial personnel instruction is a stage contact");
    Wait(tutorial, player, 800);
    voiceCue = tutorial.ConsumeVoiceCue();
    success &= Check(voiceCue.path != nullptr &&
        std::string_view(voiceCue.path) == "visual_link.wav" &&
        voiceCue.type == TutorialVoiceCueType::Reminder,
        "repeated personnel instruction is a reminder without a stage beep");
    GameInput fullInput;
    fullInput.moveX = 1.0f;
    fullInput.leftPunchKeyDown = fullInput.leftMouseDown = true;
    fullInput.dodge.pressed = true;
    const GameInput filtered = tutorial.FilterInput(fullInput);
    success &= Check(filtered.moveX == 0.0f && !filtered.leftPunchKeyDown &&
        !filtered.leftMouseDown && !filtered.dodge.pressed,
        "VisualLink filters movement, arms and dodge");
    Wait(tutorial, player);
    player.cameraYaw = 1.6f;
    GameInput view;
    view.switchView.pressed = true;
    tutorial.Update(1.0f / 60.0f, view, player);
    voiceCue = tutorial.ConsumeVoiceCue();
    success &= Check(voiceCue.path != nullptr &&
        voiceCue.type == TutorialVoiceCueType::System,
        "step completion is a system voice without a stage beep");
    for (int index = 0; index < 80; ++index)
        tutorial.Update(1.0f / 60.0f, {}, player, true);
    success &= Check(tutorial.GetStep() == TutorialStep::VisualLink &&
        tutorial.IsConfirming(), "confirmation waits for the system voice");
    tutorial.Update(1.0f / 60.0f, {}, player, false);
    voiceCue = tutorial.ConsumeVoiceCue();
    success &= Check(voiceCue.path != nullptr &&
        std::string_view(voiceCue.path) == "mobility.wav" &&
        voiceCue.type == TutorialVoiceCueType::Stage,
        "next tutorial step is a new stage contact");
    success &= Check(tutorial.GetStep() == TutorialStep::Mobility &&
        tutorial.IsCockpitConnected(), "VisualLink connects cockpit");
    player.cameraDriving = false;
    player.cameraYaw += 0.1f;
    tutorial.Update(1.0f / 60.0f, {}, player);
    success &= Check(tutorial.IsCockpitConnected() &&
        tutorial.GetStep() == TutorialStep::Mobility,
        "VisualLink completion remains valid after the view detaches");
    Wait(tutorial, player);
    player.cameraYaw = 2.2f;
    player.playerPosition.z = 5.1f;
    tutorial.Update(1.0f / 60.0f, {}, player);
    success &= Check(tutorial.GetLookAngle() == 0.0f &&
        tutorial.GetMoveDistance() == 0.0f && !tutorial.IsConfirming(),
        "Mobility does not count detached look or movement");
    player.cameraDriving = true;
    player.cameraYaw = 0.0f;
    tutorial.Update(1.0f / 60.0f, {}, player);
    success &= Check(tutorial.GetLookAngle() == 0.0f,
        "Mobility excludes the tick that reconnects the view");
    player.cameraYaw = 0.3f;
    player.playerPosition.z += 3.0f;
    tutorial.Update(1.0f / 60.0f, {}, player);
    player.cameraDriving = false;
    player.cameraYaw = 2.0f;
    player.playerPosition.z += 4.0f;
    tutorial.Update(1.0f / 60.0f, {}, player);
    success &= Check(tutorial.GetMoveDistance() < 5.0f && !tutorial.IsConfirming(),
        "Detaching pauses Mobility without losing prior progress");
    player.cameraDriving = true;
    player.cameraYaw = 0.3f;
    tutorial.Update(1.0f / 60.0f, {}, player);
    player.cameraYaw = 0.6f;
    player.playerPosition.z += 2.1f;
    tutorial.Update(1.0f / 60.0f, {}, player);
    Wait(tutorial, player);
    success &= Check(tutorial.GetStep() == TutorialStep::Punch,
        "Mobility requires movement and look");
    voiceCue = tutorial.ConsumeVoiceCue();
    success &= Check(voiceCue.path != nullptr &&
        std::string_view(voiceCue.path) == "punch.wav",
        "Punch uses its own voice clip");
    fullInput.shiftDown = true;
    fullInput.rightMouseDown = true;
    fullInput.switchView.pressed = true;
    fullInput.toggleThirdPerson.pressed = true;
    fullInput.lookX = 0.5f;
    fullInput.lookY = -0.25f;
    const GameInput punchInput = tutorial.FilterInput(fullInput);
    success &= Check(punchInput.leftMouseDown && punchInput.rightMouseDown &&
        punchInput.leftPunchKeyDown && !punchInput.allowRocketCharge &&
        !punchInput.dodge.pressed,
        "Punch step keeps Shift+mouse and keyboard Punch while blocking Rocket");
    player.leftPunchHit = player.rightPunchHit = true;
    tutorial.Update(1.0f / 60.0f, {}, player);
    player.leftPunchHit = player.rightPunchHit = false;
    Wait(tutorial, player);
    success &= Check(tutorial.GetStep() == TutorialStep::RocketPunch,
        "both ordinary punches advance to RocketPunch");
    voiceCue = tutorial.ConsumeVoiceCue();
    success &= Check(voiceCue.path != nullptr &&
        std::string_view(voiceCue.path) == "rocket_punch.wav",
        "Rocket Punch uses its own voice clip");
    success &= Check(tutorial.FilterInput(fullInput).allowRocketCharge,
        "Rocket Punch step restores mouse Rocket input");
    player.leftRocketHit = player.rightRocketHit = true;
    tutorial.Update(1.0f / 60.0f, {}, player);
    player.leftRocketHit = player.rightRocketHit = false;
    Wait(tutorial, player);
    success &= Check(tutorial.GetStep() == TutorialStep::Defense,
        "both returned rockets advance to Defense");
    voiceCue = tutorial.ConsumeVoiceCue();
    success &= Check(voiceCue.path != nullptr &&
        std::string_view(voiceCue.path) == "defense.wav",
        "Defense uses its own voice clip");
    for (int tick = 0; tick < TutorialSession::kRadioBeepTicks +
        TutorialSession::StageVoiceDurationTicks(TutorialStep::Defense); ++tick)
        tutorial.Update(1.0f / 60.0f, {}, player, false, true);
    success &= Check(!tutorial.IsDefenseInstructionComplete(),
        "Defense waits while the personnel voice is playing");
    tutorial.Update(1.0f / 60.0f, {}, player, false, false);
    success &= Check(tutorial.IsDefenseInstructionComplete(),
        "Defense becomes ready after the personnel voice finishes");
    tutorial.Update(1.0f / 60.0f, {}, player, false, true);
    success &= Check(tutorial.IsDefenseInstructionComplete(),
        "Later reminder voice does not delay subsequent training missiles");
    const GameInput defenseInput = tutorial.FilterInput(fullInput);
    success &= Check(defenseInput.moveX == 0.0f &&
        defenseInput.moveY == 0.0f && !defenseInput.leftPunchKeyDown &&
        !defenseInput.rightMouseDown && !defenseInput.allowRocketCharge &&
        !defenseInput.dodge.pressed,
        "Defense locks movement and attacks while the shield is demonstrated");
    success &= Check(defenseInput.switchView.pressed &&
        defenseInput.toggleThirdPerson.pressed &&
        defenseInput.lookX == fullInput.lookX &&
        defenseInput.lookY == fullInput.lookY,
        "Defense keeps manual view and third-person inspection available");
    player.playerHit = true;
    player.defenseIntercepted = true;
    tutorial.Update(1.0f / 60.0f, {}, player);
    success &= Check(tutorial.GetStep() == TutorialStep::Defense &&
        !tutorial.IsConfirming(),
        "Defense does not complete from HP damage or an intercepted missile");
    player.playerHit = false;
    player.defenseIntercepted = false;
    player.shieldAbsorbed = true;
    tutorial.Update(1.0f / 60.0f, {}, player);
    player.shieldAbsorbed = false;
    for (int step = 0; step < 80 && tutorial.GetStep() != TutorialStep::Dodge; ++step)
        tutorial.Update(1.0f / 60.0f, {}, player);
    success &= Check(tutorial.GetStep() == TutorialStep::Dodge,
        "shield hit advances to Dodge");
    voiceCue = tutorial.ConsumeVoiceCue();
    success &= Check(voiceCue.path != nullptr &&
        std::string_view(voiceCue.path) == "dodge.wav",
        "Dodge uses its own voice clip");
    TutorialSession unavailableDodge = tutorial;
    unavailableDodge.Update(1.0f / 60.0f, fullInput, player);
    Wait(unavailableDodge, player);
    success &= Check(unavailableDodge.GetStep() == TutorialStep::Dodge &&
        !unavailableDodge.IsConfirming(),
        "A dodge press that did not activate cannot complete the tutorial");
    player.dodgeStarted = true;
    tutorial.Update(1.0f / 60.0f, {}, player);
    player.dodgeStarted = false;
    success &= Check(!tutorial.IsConfirming(),
        "An early successful dodge is recorded during the stage delay");
    Wait(tutorial, player);
    success &= Check(tutorial.IsComplete() &&
        tutorial.FilterInput(fullInput).moveX == 1.0f,
        "A dodge on the first tick enters unrestricted practice without another press");
    success &= Check(std::string_view(TutorialSession::StageVoicePath(
            TutorialStep::Complete)) == "free_practice.wav",
        "free practice uses its own voice clip");
    tutorial.Start(player);
    tutorial.SkipToFreePractice();
    voiceCue = tutorial.ConsumeVoiceCue();
    success &= Check(tutorial.IsComplete() && tutorial.IsCockpitConnected(),
        "Tutorial skip enters free practice");
    success &= Check(voiceCue.path != nullptr &&
        voiceCue.type == TutorialVoiceCueType::System,
        "Tutorial skip does not queue a personnel stage contact");
    return success ? 0 : 1;
}
