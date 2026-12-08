#pragma once

#include "Game/GameFlow.h"
#include "Rendering/CombatRadar.h"
#include "Rendering/CombatAimGuide.h"

class TutorialSession;
class TutorialEncounter;
class TutorialIntroPresentation;
class HudRevealTimeline;
class CombatSession;
class FirstPersonGame;
class UiDrawList;
class CockpitPresentation;
struct ModelScene;

void DrawBossAttackTransmission(UiDrawList& list, const CombatSession& battle);

void BuildFullGameUi(const FlowScreenState& flow, const TutorialSession* tutorial,
    const CombatSession* battle, const FirstPersonGame& player,
    double elapsedSeconds, const CockpitPresentation& cockpit,
    bool combatDataVisible, const ModelScene& scene, UiDrawList& list,
    float damageVignetteAlpha = 0.0f,
    int outputWidth = 1280, int outputHeight = 720,
    const TutorialEncounter* tutorialEncounter = nullptr,
    RadarDisplayMode radarMode = RadarDisplayMode::Both,
    const TutorialIntroPresentation* tutorialIntro = nullptr,
    const HudRevealTimeline* hudReveal = nullptr,
    AimGuideMode aimGuideMode = AimGuideMode::CrossAndCoverage,
    bool combatThirdPerson = false);
