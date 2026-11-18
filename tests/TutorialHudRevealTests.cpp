#include "Gameplay/Tutorial/TutorialHudReveal.h"
#include "Platform/FixedStepClock.h"

#include <cmath>
#include <cstdio>

namespace {
bool Check(bool condition, const char* message) {
    if (!condition) std::printf("FAIL: %s\n", message);
    return condition;
}
}

int main() {
    bool pass = true;
    TutorialHudReveal reveal;
    const auto update = [&](bool base, bool connected, TutorialStep step,
                            int ticks = 1) {
        for (int tick = 0; tick < ticks; ++tick)
            reveal.Update(base, connected, step);
    };
    update(false, false, TutorialStep::VisualLink, 306);
    pass &= Check(!reveal.IsVisible(TutorialHudGroup::Base) &&
        !reveal.IsVisible(TutorialHudGroup::Armor),
        "startup does not reveal the tutorial HUD");
    update(true, false, TutorialStep::VisualLink);
    pass &= Check(reveal.IsVisible(TutorialHudGroup::Base) &&
        reveal.GetTravelProgress(TutorialHudGroup::Base) == 0.0f &&
        !reveal.IsVisible(TutorialHudGroup::Armor),
        "Base starts at the shield activation tick");
    update(false, false, TutorialStep::VisualLink,
        TutorialHudReveal::kHoldTicks);
    pass &= Check(reveal.GetTravelProgress(TutorialHudGroup::Base) == 0.0f,
        "Base holds at the center for fifteen ticks");
    update(false, false, TutorialStep::VisualLink,
        TutorialHudReveal::kMoveTicks / 2);
    pass &= Check(std::abs(reveal.GetTravelProgress(
        TutorialHudGroup::Base) - 0.5f) < 0.001f,
        "Base is halfway through its movement at the midpoint");
    update(false, true, TutorialStep::Punch);
    pass &= Check(reveal.IsVisible(TutorialHudGroup::Armor) &&
        reveal.IsVisible(TutorialHudGroup::LeftArm) &&
        !reveal.IsVisible(TutorialHudGroup::RightArm),
        "armor and left arm start at their unlocks");
    update(false, true, TutorialStep::Punch,
        TutorialHudReveal::kRightArmDelayTicks);
    pass &= Check(reveal.IsVisible(TutorialHudGroup::RightArm),
        "right arm starts twelve ticks after the left");
    update(false, true, TutorialStep::Defense);
    pass &= Check(reveal.IsVisible(TutorialHudGroup::Shield) &&
        !reveal.IsVisible(TutorialHudGroup::Dodge),
        "shield waits for Defense");
    update(false, true, TutorialStep::Dodge);
    pass &= Check(reveal.IsVisible(TutorialHudGroup::Dodge),
        "dodge waits for Dodge");
    reveal.CompleteAll();
    pass &= Check(reveal.GetTravelProgress(TutorialHudGroup::Base) == 1.0f &&
        reveal.GetTravelProgress(TutorialHudGroup::Dodge) == 1.0f,
        "skip snaps every group to its destination");
    reveal.Reset();
    pass &= Check(!reveal.IsVisible(TutorialHudGroup::Base) &&
        !reveal.IsVisible(TutorialHudGroup::Dodge),
        "a new Tutorial starts with a hidden HUD");

    float referenceProgress = -1.0f;
    for (const int framesPerSecond : {30, 60, 120}) {
        FixedStepClock clock;
        TutorialHudReveal timedReveal;
        for (int frame = 0; frame < framesPerSecond / 2; ++frame) {
            const int steps = clock.Advance(1.0 / framesPerSecond);
            for (int step = 0; step < steps; ++step)
                timedReveal.Update(true, false, TutorialStep::VisualLink);
        }
        const float progress = timedReveal.GetTravelProgress(TutorialHudGroup::Base);
        if (referenceProgress < 0.0f) referenceProgress = progress;
        pass &= Check(std::abs(progress - referenceProgress) < 0.001f,
            "30/60/120 FPS produces the same HUD position at the same fixed time");
    }
    return pass ? 0 : 1;
}
