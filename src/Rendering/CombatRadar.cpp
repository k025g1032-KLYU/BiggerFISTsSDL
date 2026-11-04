#include "Rendering/CombatRadar.h"

#include "Collision/Collision.h"
#include "Game/FirstPersonGame.h"
#include "Gameplay/Combat/CombatSession.h"
#include "Gameplay/Player/FirstPersonTuning.h"
#include "Gameplay/Tutorial/TutorialSession.h"
#include "Rendering/UiRenderer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <optional>
#include <unordered_set>
#include <vector>

namespace {
constexpr float kRadarCenterX = 1165.0f;
constexpr float kRadarCenterY = 540.0f;
constexpr float kCrossCenterX = 640.0f;
constexpr float kCrossCenterY = 360.0f;
constexpr float kOuterRadius = 75.0f;
constexpr float kDirectionRingRadius = 60.0f;
constexpr float kWorldRange = 40.0f;
constexpr UiColor kRing{0.82f, 0.90f, 0.88f, 0.25f};
constexpr UiColor kDirectionOutline{0.90f, 0.94f, 0.93f, 0.55f};
constexpr UiColor kBossOutline{1.0f, 1.0f, 1.0f, 1.0f};
constexpr UiColor kForwardLabel{0.82f, 0.90f, 0.88f, 0.75f};
constexpr UiColor kOutline{0.90f, 0.94f, 0.93f, 0.92f};
constexpr UiColor kCross{0.15f, 0.95f, 0.35f, 1.0f};
constexpr UiColor kLeftRay{0.20f, 0.85f, 1.0f, 0.58f};
constexpr UiColor kRightRay{1.0f, 0.55f, 0.12f, 0.58f};
constexpr UiColor kLeftAim{0.20f, 0.85f, 1.0f, 0.95f};
constexpr UiColor kRightAim{1.0f, 0.55f, 0.12f, 0.95f};
constexpr float kBossDiamondAngle = std::numbers::pi_v<float> * 0.25f;

UiColor ContactColor(RadarContactKind kind) {
    switch (kind) {
    case RadarContactKind::Enemy: return {0.03f, 0.03f, 0.04f, 1.0f};
    case RadarContactKind::Boss: return {0.0f, 0.0f, 0.0f, 1.0f};
    case RadarContactKind::Projectile: return {1.0f, 0.10f, 0.10f, 1.0f};
    case RadarContactKind::Target: return {0.10f, 0.88f, 0.91f, 1.0f};
    }
    return {};
}

std::vector<const RadarContact*> OrderedRadarContacts(
    const std::vector<RadarContact>& contacts) {
    std::unordered_set<std::string> drawnIds;
    std::vector<const RadarContact*> ordered;
    ordered.reserve(contacts.size());
    for (const RadarContact& contact : contacts)
        if (drawnIds.insert(contact.id).second)
            ordered.push_back(&contact);
    std::stable_partition(ordered.begin(), ordered.end(),
        [](const RadarContact* contact) {
            return contact->kind != RadarContactKind::Boss;
        });
    return ordered;
}

void DrawBossMarker(UiDrawList& list, const RadarPoint& point,
    float fillAlpha) {
    list.RotatedRectangle(point.x, point.y, 8.0f, 8.0f,
        kBossDiamondAngle, kBossOutline);
    UiColor fill = ContactColor(RadarContactKind::Boss);
    fill.a = fillAlpha;
    list.RotatedRectangle(point.x, point.y, 5.0f, 5.0f,
        kBossDiamondAngle, fill);
}

Vector3 InterpolatedContactPosition(const RadarContact& contact, float alpha) {
    return {
        contact.previousPosition.x +
            (contact.position.x - contact.previousPosition.x) * alpha,
        contact.previousPosition.y +
            (contact.position.y - contact.previousPosition.y) * alpha,
        contact.previousPosition.z +
            (contact.position.z - contact.previousPosition.z) * alpha};
}

void DrawRing(UiDrawList& list, float centerX, float centerY,
    float radius, UiColor color) {
    constexpr int kSegments = 48;
    constexpr float kStep = 2.0f * std::numbers::pi_v<float> / kSegments;
    for (int index = 0; index < kSegments; ++index) {
        const float angle = (index + 0.5f) * kStep;
        list.RotatedRectangle(centerX + std::cos(angle) * radius,
            centerY + std::sin(angle) * radius,
            2.0f * radius * std::sin(kStep * 0.5f) + 0.35f, 1.0f,
            angle + std::numbers::pi_v<float> * 0.5f, color);
    }
}

struct FlightInterval { float begin; float end; };

std::optional<FlightInterval> ClipFlightToRadar(const Vector3& playerPosition,
    const RocketAimTrajectory& trajectory) {
    if (!std::isfinite(trajectory.flightDistance) ||
        trajectory.flightDistance <= 0.0f) return std::nullopt;
    const float x = trajectory.start.x - playerPosition.x;
    const float z = trajectory.start.z - playerPosition.z;
    const float dx = trajectory.direction.x;
    const float dz = trajectory.direction.z;
    const float a = dx * dx + dz * dz;
    if (a <= 0.0f) return std::nullopt;
    const float b = x * dx + z * dz;
    const float c = x * x + z * z - kWorldRange * kWorldRange;
    const float discriminant = b * b - a * c;
    if (discriminant <= 0.0f) return std::nullopt;
    const float root = std::sqrt(discriminant);
    const float begin = std::max(0.0f, (-b - root) / a);
    const float end = std::min(trajectory.flightDistance, (-b + root) / a);
    if (end <= begin) return std::nullopt;
    return FlightInterval{begin, end};
}

void DrawArmRay(UiDrawList& list, const Vector3& playerPosition,
    float bodyYaw, const RocketAimTrajectory& trajectory, UiColor color) {
    const auto interval = ClipFlightToRadar(playerPosition, trajectory);
    if (!interval) return;
    constexpr float kWorldStep = 0.5f;
    const int segments = std::max(1, static_cast<int>(
        std::ceil((interval->end - interval->begin) / kWorldStep)));
    for (int index = 0; index < segments; ++index) {
        const float firstDistance = interval->begin +
            (interval->end - interval->begin) * index / segments;
        const float secondDistance = interval->begin +
            (interval->end - interval->begin) * (index + 1) / segments;
        const Vector3 firstWorld{
            trajectory.start.x + trajectory.direction.x * firstDistance,
            trajectory.start.y + trajectory.direction.y * firstDistance,
            trajectory.start.z + trajectory.direction.z * firstDistance};
        const Vector3 secondWorld{
            trajectory.start.x + trajectory.direction.x * secondDistance,
            trajectory.start.y + trajectory.direction.y * secondDistance,
            trajectory.start.z + trajectory.direction.z * secondDistance};
        const RadarPoint first = ProjectRadarContact(playerPosition, bodyYaw,
            firstWorld);
        const RadarPoint second = ProjectRadarContact(playerPosition, bodyYaw,
            secondWorld);
        if (!first.visible || !second.visible) continue;
        const float dx = second.x - first.x;
        const float dy = second.y - first.y;
        const float length = std::hypot(dx, dy);
        if (length <= 0.0f) continue;
        list.RotatedRectangle((first.x + second.x) * 0.5f,
            (first.y + second.y) * 0.5f, length, 1.5f,
            std::atan2(dy, dx), color);
    }
}
}

RadarPoint ProjectRadarContact(const Vector3& playerPosition, float bodyYaw,
    const Vector3& targetPosition) {
    const float dx = targetPosition.x - playerPosition.x;
    const float dz = targetPosition.z - playerPosition.z;
    const float distance = std::hypot(dx, dz);
    if (!std::isfinite(distance) || distance > kWorldRange ||
        !std::isfinite(bodyYaw)) return {};
    if (distance < 0.0001f)
        return {kRadarCenterX, kRadarCenterY, true};
    const float radius = kOuterRadius * distance / kWorldRange;
    const float right = dx * std::cos(bodyYaw) - dz * std::sin(bodyYaw);
    const float forward = dx * std::sin(bodyYaw) + dz * std::cos(bodyYaw);
    return {kRadarCenterX + right / distance * radius,
        kRadarCenterY - forward / distance * radius, true};
}

RadarPoint ProjectDirectionRingContact(const Vector3& playerPosition,
    float cameraYaw, const Vector3& targetPosition) {
    const float dx = targetPosition.x - playerPosition.x;
    const float dz = targetPosition.z - playerPosition.z;
    const float distance = std::hypot(dx, dz);
    if (!std::isfinite(distance) || distance < 0.0001f ||
        !std::isfinite(cameraYaw)) return {};
    const float right = dx * std::cos(cameraYaw) - dz * std::sin(cameraYaw);
    const float forward = dx * std::sin(cameraYaw) + dz * std::cos(cameraYaw);
    return {kCrossCenterX + right / distance * kDirectionRingRadius,
        kCrossCenterY - forward / distance * kDirectionRingRadius, true};
}

std::vector<RadarContact> CollectRadarContacts(const FirstPersonGame& player,
    const CombatSession* battle, const TutorialSession* tutorial) {
    std::vector<RadarContact> contacts;
    std::unordered_set<std::string> ids;
    if (battle) {
        for (const BattleHitbox& hitbox : battle->GetHitboxes()) {
            RadarContactKind kind;
            switch (hitbox.kind) {
            case BattleHitboxKind::Enemy: kind = RadarContactKind::Enemy; break;
            case BattleHitboxKind::BossCore: kind = RadarContactKind::Boss; break;
            case BattleHitboxKind::Projectile:
                kind = RadarContactKind::Projectile; break;
            default: continue;
            }
            if (ids.insert(hitbox.id).second)
                contacts.push_back({hitbox.id, kind,
                    hitbox.previousCenter, hitbox.center, hitbox.radius});
        }
    }
    for (const FirstPersonTarget& target : player.GetTargets()) {
        if (target.hitPoints <= 0 || (battle &&
                target.displayKind != TargetDisplayKind::Static)) continue;
        if (tutorial && target.displayKind == TargetDisplayKind::Static &&
            !tutorial->ShouldShowTargets()) continue;
        RadarContactKind kind = RadarContactKind::Target;
        switch (target.displayKind) {
        case TargetDisplayKind::Enemy: kind = RadarContactKind::Enemy; break;
        case TargetDisplayKind::Boss: kind = RadarContactKind::Boss; break;
        case TargetDisplayKind::Projectile:
            kind = RadarContactKind::Projectile; break;
        case TargetDisplayKind::Static: break;
        }
        if (ids.insert(target.id).second)
            contacts.push_back({target.id, kind,
                target.previousPosition, target.position, target.radius});
    }
    return contacts;
}

namespace {
void DrawRadarFace(UiDrawList& list) {
    list.SetPlacement(UiPlacement::RightEdge);
    DrawRing(list, kRadarCenterX, kRadarCenterY, kOuterRadius, kRing);
    list.Text("FWD", kRadarCenterX - 13.5f,
        kRadarCenterY - kOuterRadius - 25.0f,
        1.0f, kForwardLabel);
}

void DrawRadarCenter(UiDrawList& list) {
    list.SetPlacement(UiPlacement::RightEdge);
    list.Rectangle(kRadarCenterX - 0.75f, kRadarCenterY - 4.5f,
        1.5f, 9.0f, kCross);
    list.Rectangle(kRadarCenterX - 4.5f, kRadarCenterY - 0.75f,
        9.0f, 1.5f, kCross);
    list.SetPlacement(UiPlacement::Safe);
}

void DrawAimOutline(UiDrawList& list, const RadarPoint& point,
    float size, UiColor color) {
    const float edge = point.x - size * 0.5f;
    const float top = point.y - size * 0.5f;
    list.Rectangle(edge, top, size, 1.0f, color);
    list.Rectangle(edge, top + size - 1.0f, size, 1.0f, color);
    list.Rectangle(edge, top + 1.0f, 1.0f, size - 2.0f, color);
    list.Rectangle(edge + size - 1.0f, top + 1.0f,
        1.0f, size - 2.0f, color);
}

bool IsRocketAimHit(const RocketAimTrajectory& trajectory,
    const RadarContact& contact) {
    if (trajectory.damageDistance <= 0.0f || contact.radius <= 0.0f)
        return false;
    const Vector3 end{
        trajectory.start.x + trajectory.direction.x * trajectory.damageDistance,
        trajectory.start.y + trajectory.direction.y * trajectory.damageDistance,
        trajectory.start.z + trajectory.direction.z * trajectory.damageDistance};
    return Collision::SweepSphereAgainstSphere(trajectory.start, end,
        FirstPersonTuning::kFistRadius,
        {contact.position, contact.radius}).didHit;
}

void DrawRadarMarkers(UiDrawList& list, const Vector3& playerPosition,
    float bodyYaw, const std::vector<RadarContact>& contacts,
    float interpolationAlpha,
    const std::array<RocketAimTrajectory, 2>* aimTrajectories = nullptr) {
    const float alpha = std::clamp(interpolationAlpha, 0.0f, 1.0f);
    for (const RadarContact* selected : OrderedRadarContacts(contacts)) {
        const RadarContact& contact = *selected;
        const Vector3 position = InterpolatedContactPosition(contact, alpha);
        const RadarPoint point = ProjectRadarContact(playerPosition, bodyYaw,
            position);
        if (!point.visible) continue;
        if (contact.kind == RadarContactKind::Boss)
            DrawBossMarker(list, point, 1.0f);
        else {
            if (contact.kind == RadarContactKind::Enemy)
                list.Rectangle(point.x - 5.0f, point.y - 5.0f,
                    10.0f, 10.0f, kOutline);
            list.Rectangle(point.x - 3.5f, point.y - 3.5f,
                7.0f, 7.0f, ContactColor(contact.kind));
        }
        if (aimTrajectories) {
            if (IsRocketAimHit((*aimTrajectories)[0], contact))
                DrawAimOutline(list, point, 13.0f, kLeftAim);
            if (IsRocketAimHit((*aimTrajectories)[1], contact))
                DrawAimOutline(list, point, 17.0f, kRightAim);
        }
    }
    list.SetPlacement(UiPlacement::Safe);
}
}

void DrawCombatRadarContacts(UiDrawList& list, const Vector3& playerPosition,
    float bodyYaw, const std::vector<RadarContact>& contacts,
    float interpolationAlpha) {
    DrawRadarFace(list);
    DrawRadarMarkers(list, playerPosition, bodyYaw, contacts,
        interpolationAlpha);
    DrawRadarCenter(list);
}

void DrawCombatDirectionRingContacts(UiDrawList& list,
    const Vector3& playerPosition, float cameraYaw,
    const std::vector<RadarContact>& contacts, float interpolationAlpha) {
    list.SetPlacement(UiPlacement::Safe);
    DrawRing(list, kCrossCenterX, kCrossCenterY,
        kDirectionRingRadius, kRing);
    const float alpha = std::clamp(interpolationAlpha, 0.0f, 1.0f);
    for (const RadarContact* selected : OrderedRadarContacts(contacts)) {
        const RadarContact& contact = *selected;
        const RadarPoint point = ProjectDirectionRingContact(playerPosition,
            cameraYaw, InterpolatedContactPosition(contact, alpha));
        if (!point.visible) continue;
        if (contact.kind == RadarContactKind::Boss)
            DrawBossMarker(list, point, 0.70f);
        else {
            if (contact.kind == RadarContactKind::Enemy)
                list.Rectangle(point.x - 4.5f, point.y - 4.5f,
                    9.0f, 9.0f, kDirectionOutline);
            UiColor color = ContactColor(contact.kind);
            color.a = 0.70f;
            list.Rectangle(point.x - 3.5f, point.y - 3.5f,
                7.0f, 7.0f, color);
        }
    }
}

void DrawCombatReticle(UiDrawList& list) {
    list.SetPlacement(UiPlacement::Safe);
    list.Rectangle(kCrossCenterX - 1.5f, kCrossCenterY - 9.0f,
        3.0f, 18.0f, kCross);
    list.Rectangle(kCrossCenterX - 9.0f, kCrossCenterY - 1.5f,
        18.0f, 3.0f, kCross);
}

RadarDisplayMode NextRadarDisplayMode(RadarDisplayMode mode) {
    switch (mode) {
    case RadarDisplayMode::None: return RadarDisplayMode::CenterOnly;
    case RadarDisplayMode::CenterOnly: return RadarDisplayMode::CornerOnly;
    case RadarDisplayMode::CornerOnly: return RadarDisplayMode::Both;
    case RadarDisplayMode::Both: return RadarDisplayMode::None;
    }
    return RadarDisplayMode::CenterOnly;
}

void DrawCombatRadar(UiDrawList& list, const FirstPersonGame& player,
    const CombatSession* battle, const TutorialSession* tutorial,
    float interpolationAlpha, RadarDisplayMode mode) {
    if (mode == RadarDisplayMode::None) return;
    const float alpha = std::clamp(interpolationAlpha, 0.0f, 1.0f);
    const Vector3& previous = player.GetPlayer().GetPreviousPosition();
    const Vector3& current = player.GetPlayer().GetPosition();
    const Vector3 displayPosition{
        previous.x + (current.x - previous.x) * alpha,
        previous.y + (current.y - previous.y) * alpha,
        previous.z + (current.z - previous.z) * alpha};
    const float bodyYaw = player.GetPlayer().GetBodyYaw();
    const std::vector<RadarContact> contacts =
        CollectRadarContacts(player, battle, tutorial);
    if (mode == RadarDisplayMode::CornerOnly || mode == RadarDisplayMode::Both) {
        DrawRadarFace(list);
        list.SetPlacement(UiPlacement::RightEdge);
        const std::array<RocketAimTrajectory, 2> aims{
            player.GetLeftArm().GetRocketAimTrajectory(current, bodyYaw),
            player.GetRightArm().GetRocketAimTrajectory(current, bodyYaw)};
        DrawArmRay(list, current, bodyYaw, aims[0], kLeftRay);
        DrawArmRay(list, current, bodyYaw, aims[1], kRightRay);
        DrawRadarMarkers(list, current, bodyYaw, contacts, 1.0f, &aims);
        DrawRadarCenter(list);
    }
    if (mode == RadarDisplayMode::CenterOnly || mode == RadarDisplayMode::Both)
        DrawCombatDirectionRingContacts(list, displayPosition,
            player.GetCamera().GetYaw(), contacts, alpha);
}
