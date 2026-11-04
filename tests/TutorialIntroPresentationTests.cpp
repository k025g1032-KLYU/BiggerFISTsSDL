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
    const auto advanceTo = [&intro](int tick) {
        while (intro.GetIntroTick() < tick) intro.Update();
    };
    advanceTo(TutorialIntroPresentation::kRadioBeepTicks);
    pass &= Check(intro.IsIntroVoiceActive() &&
        std::string_view(intro.GetSubtitleLine1()) ==
            "ARSENAL CHIEF HERE." &&
        intro.GetBaseFacingProgress() == 0.0f,
        "the first caption and camera turn wait for the radio beep");
    advanceTo(TutorialIntroPresentation::kBaseVoiceStartTick);
    pass &= Check(std::string_view(intro.GetSubtitleLine1()) ==
            "THAT IS THE BASE." &&
        intro.GetBaseFacingProgress() == 0.0f,
        "Base voice begins after the connection voice");
    advanceTo(TutorialIntroPresentation::kBaseVoiceStartTick + 24);
    pass &= Check(std::abs(intro.GetBaseFacingProgress() - 0.5f) < 0.0001f,
        "camera turns halfway during the Base voice");
    advanceTo(TutorialIntroPresentation::kShieldVoiceStartTick);
    pass &= Check(std::string_view(intro.GetSubtitleLine1()) ==
        "THE GENERATOR POWERS" && intro.GetBaseFacingProgress() == 1.0f &&
        intro.GetGeneratorRise() == 0.0f,
        "generator voice starts at the beginning of its rise");
    advanceTo(TutorialIntroPresentation::kRiseStartTick + 90);
    pass &= Check(intro.GetGeneratorRise() > 0.0f &&
        intro.GetGeneratorRise() < 1.0f,
        "generator rises during its own voice");
    advanceTo(TutorialIntroPresentation::kRiseEndTick);
    pass &= Check(intro.GetGeneratorRise() == 1.0f &&
        intro.GetShieldOpacity() == 0.0f,
        "generator finishes rising before the shield activates");
    advanceTo(TutorialIntroPresentation::kRiseEndTick + 60);
    pass &= Check(intro.GetShieldOpacity() > 0.0f &&
        intro.GetShieldOpacity() < 1.0f,
        "shield activates during its voice");
    advanceTo(TutorialIntroPresentation::kShieldEndTick);
    pass &= Check(intro.GetShieldOpacity() == 1.0f,
        "shield reaches full opacity");
    advanceTo(TutorialIntroPresentation::kDurationTicks);
    pass &= Check(!intro.IsActive() && !intro.IsCommunicationVisible() &&
        intro.GetGeneratorRise() == 1.0f && intro.GetShieldOpacity() == 1.0f,
        "briefing hands off after all three voices");
    intro.ShowPersonnelCue(TutorialStep::Punch);
    pass &= Check(intro.IsCommunicationVisible() &&
        std::string_view(intro.GetSubtitleLine1()) ==
            "THE ARMS WORK INDEPENDENTLY.",
        "later personnel cues show the current tutorial caption");
    for (int tick = 0; tick < 375; ++tick) intro.Update();
    pass &= Check(!intro.IsCommunicationVisible(),
        "personnel panel stays until the Punch voice ends");
    intro.ShowPersonnelCue(TutorialStep::Complete);
    pass &= Check(std::string_view(intro.GetSubtitleLine3()) ==
        "SO GO AHEAD AND PRACTICE.",
        "free practice has its own caption");
    for (int tick = 0; tick < 633; ++tick) intro.Update();
    pass &= Check(intro.IsCommunicationVisible(),
        "free practice caption remains visible for the longer recording");
    for (int tick = 633; tick < 864 + 12; ++tick) intro.Update();
    pass &= Check(!intro.IsCommunicationVisible(),
        "free practice caption ends after the recording");
    intro.Start();
    intro.Reset();
    pass &= Check(!intro.IsActive() && !intro.IsCommunicationVisible(),
        "skipping or leaving tutorial clears the briefing");
    for (const int renderFps : {30, 60, 120}) {
        TutorialIntroPresentation replay;
        FixedStepClock clock;
        replay.Start();
        for (int frame = 0; frame < renderFps * 20; ++frame) {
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
