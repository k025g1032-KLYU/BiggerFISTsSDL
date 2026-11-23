#include "Gameplay/Tutorial/TutorialHudReveal.h"
#include "Gameplay/Cockpit/CockpitPresentation.h"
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

    CockpitHudReveal startup;
    startup.StartStartup();
    CockpitHudVisibility visibility{false, false, false, false,
        false, false, false};
    visibility.base = visibility.armor = visibility.shield = true;
    startup.UpdateStartup(visibility);
    pass &= Check(startup.IsVisible(TutorialHudGroup::Base) &&
        !startup.IsVisible(TutorialHudGroup::Armor) &&
        startup.GetTravelProgress(TutorialHudGroup::Base) == 0.0f,
        "startup begins with one centered group");
    for (int tick = 1; tick <= CockpitHudReveal::kGroupIntervalTicks; ++tick)
        startup.UpdateStartup(visibility);
    pass &= Check(startup.IsVisible(TutorialHudGroup::Armor) &&
        !startup.IsVisible(TutorialHudGroup::Shield),
        "simultaneous startup checks stagger their HUD groups");
    visibility.leftArm = visibility.rightArm = visibility.dodge = true;
    for (int tick = 0; tick < 85; ++tick)
        startup.UpdateStartup(visibility);
    for (const TutorialHudGroup group : {TutorialHudGroup::Base,
            TutorialHudGroup::Armor, TutorialHudGroup::Shield,
            TutorialHudGroup::LeftArm, TutorialHudGroup::RightArm,
            TutorialHudGroup::Dodge})
        pass &= Check(startup.GetTravelProgress(group) == 1.0f,
            "all startup HUD groups finish before startup ends");

    for (const CockpitMode mode : {CockpitMode::FullStartup,
            CockpitMode::QuickStartup, CockpitMode::BossStartup}) {
        CockpitPresentation checks;
        CockpitHudReveal sequence;
        checks.Start(mode);
        sequence.StartStartup();
        const int durationTicks = static_cast<int>(std::round(
            checks.GetDuration() * 60.0f));
        for (int tick = 0; tick < durationTicks - 1; ++tick) {
            sequence.UpdateStartup(checks.GetHudVisibility());
            checks.Update(1.0f / 60.0f);
        }
        for (const TutorialHudGroup group : {TutorialHudGroup::Base,
                TutorialHudGroup::Armor, TutorialHudGroup::Shield,
                TutorialHudGroup::LeftArm, TutorialHudGroup::RightArm,
                TutorialHudGroup::Dodge})
            pass &= Check(sequence.GetTravelProgress(group) == 1.0f,
                "all startup modes settle the HUD before gameplay resumes");
    }

    referenceProgress = -1.0f;
    for (const int framesPerSecond : {30, 60, 120}) {
        FixedStepClock clock;
        CockpitPresentation checks;
        CockpitHudReveal sequence;
        checks.Start(CockpitMode::QuickStartup);
        sequence.StartStartup();
        for (int frame = 0; frame < framesPerSecond / 2; ++frame) {
            const int steps = clock.Advance(1.0 / framesPerSecond);
            for (int step = 0; step < steps; ++step) {
                checks.Update(1.0f / 60.0f);
                sequence.UpdateStartup(checks.GetHudVisibility());
            }
        }
        const float progress = sequence.GetTravelProgress(TutorialHudGroup::Dodge);
        if (referenceProgress < 0.0f) referenceProgress = progress;
        pass &= Check(std::abs(progress - referenceProgress) < 0.001f,
            "30/60/120 FPS keeps startup HUD positions fixed by simulation tick");
    }

    CockpitHudReveal reboot;
    reboot.StartReboot();
    reboot.UpdateReboot(1.5f);
    pass &= Check(!reboot.IsVisible(TutorialHudGroup::Base),
        "shutdown hides HUD before the final second");
    for (int tick = 60; tick >= 0; --tick)
        reboot.UpdateReboot(static_cast<float>(tick) / 60.0f);
    pass &= Check(reboot.GetTravelProgress(TutorialHudGroup::Dodge) == 1.0f,
        "reboot HUD reaches its destination before control returns");
    reboot.Finish();
    reboot.StartReboot();
    reboot.UpdateReboot(0.2f);
    reboot.Finish();
    pass &= Check(reboot.GetTravelProgress(TutorialHudGroup::Dodge) == 1.0f,
        "short reboot and cancellation leave no displaced HUD");

    referenceProgress = -1.0f;
    for (const int framesPerSecond : {30, 60, 120}) {
        FixedStepClock clock;
        CockpitHudReveal timedReboot;
        timedReboot.StartReboot();
        int fixedTick = 0;
        for (int frame = 0; frame < framesPerSecond * 7 / 6; ++frame) {
            const int steps = clock.Advance(1.0 / framesPerSecond);
            for (int step = 0; step < steps; ++step) {
                ++fixedTick;
                timedReboot.UpdateReboot(
                    static_cast<float>(120 - fixedTick) / 60.0f);
            }
        }
        const float progress = timedReboot.GetTravelProgress(TutorialHudGroup::Base);
        if (referenceProgress < 0.0f) referenceProgress = progress;
        pass &= Check(progress > 0.0f && progress < 1.0f &&
            std::abs(progress - referenceProgress) < 0.001f,
            "30/60/120 FPS keeps reboot HUD positions fixed by simulation tick");
    }
    return pass ? 0 : 1;
}
