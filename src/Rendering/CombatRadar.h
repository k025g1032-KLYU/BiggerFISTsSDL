#pragma once

#include "Math/MathTypes.h"

#include <string>
#include <vector>

class CombatSession;
class FirstPersonGame;
class TutorialSession;
class UiDrawList;

enum class RadarContactKind { Enemy, Boss, Projectile, Target };
enum class RadarDisplayMode { None, CenterOnly, CornerOnly, Both };
RadarDisplayMode NextRadarDisplayMode(RadarDisplayMode mode);

struct RadarContact {
    std::string id;
    RadarContactKind kind = RadarContactKind::Enemy;
    Vector3 previousPosition{};
    Vector3 position{};
    float radius = 0.0f;
};

struct RadarPoint {
    float x = 0.0f;
    float y = 0.0f;
    bool visible = false;
};

RadarPoint ProjectRadarContact(const Vector3& playerPosition, float bodyYaw,
    const Vector3& targetPosition);
RadarPoint ProjectDirectionRingContact(const Vector3& playerPosition,
    float cameraYaw, const Vector3& targetPosition);
std::vector<RadarContact> CollectRadarContacts(const FirstPersonGame& player,
    const CombatSession* battle, const TutorialSession* tutorial);
void DrawCombatRadarContacts(UiDrawList& list, const Vector3& playerPosition,
    float bodyYaw, const std::vector<RadarContact>& contacts,
    float interpolationAlpha);
void DrawCombatDirectionRingContacts(UiDrawList& list,
    const Vector3& playerPosition, float cameraYaw,
    const std::vector<RadarContact>& contacts, float interpolationAlpha);
void DrawCombatReticle(UiDrawList& list);
void DrawCombatRadar(UiDrawList& list, const FirstPersonGame& player,
    const CombatSession* battle, const TutorialSession* tutorial,
    float interpolationAlpha,
    RadarDisplayMode mode = RadarDisplayMode::Both);
