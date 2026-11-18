#pragma once

class FirstPersonGame;
class CombatSession;
class TutorialSession;
class UiDrawList;
struct ModelScene;

enum class AimGuideMode {
    CrossAndCoverage,
    PunchTrajectory,
    RocketCoverage,
    Legacy
};

AimGuideMode NextAimGuideMode(AimGuideMode mode);
void DrawCombatAimGuide(UiDrawList& list, const FirstPersonGame& player,
    const ModelScene& scene, int outputWidth, int outputHeight,
    AimGuideMode mode, bool thirdPerson = false,
    const CombatSession* battle = nullptr,
    const TutorialSession* tutorial = nullptr);
