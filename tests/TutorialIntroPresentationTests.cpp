#include "Gameplay/Tutorial/TutorialIntroPresentation.h"
#include "Platform/FixedStepClock.h"

#include <cmath>
#include <cstdio>
#include <string_view>

namespace {
bool Check(bool condition, const char* label) {
    if (!condition) std::printf("FAIL: %s\n", label);
    return condition;
}
}

int main() {
    bool pass = true;
    TutorialIntroPresentation intro;
    intro.Start();
    pass &= Check(intro.IsActive() && intro.IsCommunicationVisible() &&
        intro.GetIntroTick() == 0 && intro.GetBaseFacingProgress() == 0.0f &&
        intro.GetGeneratorRise() == 0.0f &&
        intro.GetShieldOpacity() == 0.0f &&
        !intro.IsIntroVoiceActive() &&
        std::string_view(intro.GetSubtitleLine1()).empty(),
        "briefing starts with the generator underground and the shield hidden");
    for (int tick = 0; tick < TutorialIntroPresentation::kRadioBeepTicks; ++tick)
        intro.Update();
    pass &= Check(intro.IsIntroVoiceActive() &&
        std::string_view(intro.GetSubtitleLine1()) ==
            "THIS IS THE BASE. DEFEND IT." &&
        intro.GetBaseFacingProgress() == 0.0f,
        "the first caption and camera turn wait for the radio beep");
    for (int tick = 0; tick < 24; ++tick) intro.Update();
    pass &= Check(std::abs(intro.GetBaseFacingProgress() - 0.5f) < 0.0001f,
        "camera has turned halfway at 24 fixed ticks");
    for (int tick = 24; tick < 93; ++tick) intro.Update();
    pass &= Check(std::string_view(intro.GetSubtitleLine1()) ==
        "THE GENERATOR POWERS" && intro.GetBaseFacingProgress() == 1.0f &&
        intro.GetGeneratorRise() > 0.0f &&
        intro.GetGeneratorRise() < 1.0f,
        "generator rises while the second caption is shown");
    for (int tick = 93; tick < 150; ++tick) intro.Update();
    pass &= Check(intro.GetGeneratorRise() == 1.0f &&
        intro.GetShieldOpacity() == 0.0f,
        "generator finishes rising before the shield activates");
    for (int tick = 150; tick < 171; ++tick) intro.Update();
    pass &= Check(std::string_view(intro.GetSubtitleLine1()) ==
        "SHIELD ONLINE" && intro.GetShieldOpacity() > 0.0f &&
        intro.GetShieldOpacity() < 1.0f,
        "shield activation follows the test voice");
    for (int tick = 171; tick < 195; ++tick) intro.Update();
    pass &= Check(intro.GetShieldOpacity() == 1.0f,
        "shield reaches full opacity");
    for (int tick = 195; tick < TutorialIntroPresentation::kPresentationTicks; ++tick)
        intro.Update();
    pass &= Check(!intro.IsActive() && !intro.IsCommunicationVisible() &&
        intro.GetGeneratorRise() == 1.0f && intro.GetShieldOpacity() == 1.0f,
        "briefing hands off after the beep and 210 presentation ticks");
    intro.ShowPersonnelCue(TutorialStep::Punch);
    pass &= Check(intro.IsCommunicationVisible() &&
        std::string_view(intro.GetSubtitleLine1()) == "CHARGE BOTH ARMS.",
        "later personnel cues show the current tutorial caption");
    for (int tick = 0; tick < 183; ++tick) intro.Update();
    pass &= Check(!intro.IsCommunicationVisible(),
        "personnel panel closes after its fixed caption interval");
    intro.Start();
    intro.Reset();
    pass &= Check(!intro.IsActive() && !intro.IsCommunicationVisible(),
        "skipping or leaving tutorial clears the briefing");
    for (const int renderFps : {30, 60, 120}) {
        TutorialIntroPresentation replay;
        FixedStepClock clock;
        replay.Start();
        for (int frame = 0; frame < renderFps * 5; ++frame) {
            const int steps = clock.Advance(1.0 / renderFps);
            for (int step = 0; step < steps; ++step) replay.Update();
        }
        pass &= Check(replay.GetIntroTick() ==
                TutorialIntroPresentation::kDurationTicks &&
            !replay.IsActive(),
            "30/60/120 render FPS end on the same fixed briefing tick");
    }
    return pass ? 0 : 1;
}
