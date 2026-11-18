#include "Rendering/CombatAimGuide.h"

#include "Game/FirstPersonGame.h"
#include "Collision/Collision.h"
#include "Gameplay/Player/FirstPersonTuning.h"
#include "Rendering/CombatRadar.h"
#include "Rendering/UiLayout.h"
#include "Rendering/UiRenderer.h"
#include "World/ModelScene.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <vector>

namespace {
constexpr UiColor kLeftAim{0.20f, 0.85f, 1.0f, 0.55f};
constexpr UiColor kRightAim{1.0f, 0.55f, 0.12f, 0.55f};
constexpr UiColor kPunchContact{1.0f, 0.18f, 0.18f, 0.95f};
constexpr UiColor kBodyAim{0.96f, 0.96f, 0.94f, 0.90f};
constexpr UiColor kBodyOutline{0.01f, 0.02f, 0.03f, 0.90f};
constexpr Vector3 kCockpitAimAnchor{0.0f, 0.0f, 0.8f};
constexpr float kMinimumClipW = 0.0001f;
constexpr float kRocketGuideStartOffset = 1.0f;
constexpr int kCoverageSegments = 16;
constexpr int kCoverageRingCount = 6;

struct ClipPoint {
    float x = 0.0f, y = 0.0f, z = 0.0f, w = 0.0f;
};

struct ScreenPoint {
    float x = 0.0f, y = 0.0f;
};

ClipPoint ProjectClip(const Vector3& point, const Matrix4x4& matrix) {
    const float input[4]{point.x, point.y, point.z, 1.0f};
    float output[4]{};
    for (int column = 0; column < 4; ++column)
        for (int row = 0; row < 4; ++row)
            output[column] += input[row] * matrix.elements[row][column];
    return {output[0], output[1], output[2], output[3]};
}

bool IsFinite(const ClipPoint& point) {
    return std::isfinite(point.x) && std::isfinite(point.y) &&
        std::isfinite(point.z) && std::isfinite(point.w);
}

ClipPoint Interpolate(const ClipPoint& first, const ClipPoint& second, float t) {
    return {first.x + (second.x - first.x) * t,
        first.y + (second.y - first.y) * t,
        first.z + (second.z - first.z) * t,
        first.w + (second.w - first.w) * t};
}

Vector3 Interpolate(const Vector3& first, const Vector3& second, float t) {
    return {first.x + (second.x - first.x) * t,
        first.y + (second.y - first.y) * t,
        first.z + (second.z - first.z) * t};
}

ScreenPoint ToScreen(const ClipPoint& point, const UiLayout& layout) {
    return {(point.x / point.w + 1.0f) * layout.width * 0.5f,
        (1.0f - point.y / point.w) * layout.height * 0.5f};
}

bool ClipLine(ClipPoint& first, ClipPoint& second,
    float* clippedEnter = nullptr, float* clippedExit = nullptr,
    bool clipViewport = true) {
    if (!IsFinite(first) || !IsFinite(second)) return false;
    float enter = 0.0f;
    float exit = 1.0f;
    const auto plane = [&](float a, float b) {
        if (a < 0.0f && b < 0.0f) return false;
        if (a < 0.0f || b < 0.0f) {
            const float t = a / (a - b);
            if (a < 0.0f) enter = std::max(enter, t);
            else exit = std::min(exit, t);
        }
        return enter <= exit;
    };
    if (!plane(first.w - kMinimumClipW, second.w - kMinimumClipW))
        return false;
    if (clipViewport &&
        (!plane(first.x + first.w, second.x + second.w) ||
            !plane(first.w - first.x, second.w - second.x) ||
            !plane(first.y + first.w, second.y + second.w) ||
            !plane(first.w - first.y, second.w - second.y)))
        return false;
    if (!plane(first.z, second.z) ||
        !plane(first.w - first.z, second.w - second.z)) return false;
    const ClipPoint originalFirst = first;
    const ClipPoint originalSecond = second;
    first = Interpolate(originalFirst, originalSecond, enter);
    second = Interpolate(originalFirst, originalSecond, exit);
    if (first.w < kMinimumClipW || second.w < kMinimumClipW) return false;
    if (clippedEnter) *clippedEnter = enter;
    if (clippedExit) *clippedExit = exit;
    return true;
}

void DrawLine(UiDrawList& list, const UiLayout& layout,
    ScreenPoint first, ScreenPoint second, float thickness, UiColor color) {
    const float dx = second.x - first.x;
    const float dy = second.y - first.y;
    const float length = std::hypot(dx, dy);
    if (!std::isfinite(length) || length < 0.5f) return;
    const float centerX = (first.x + second.x) * 0.5f;
    const float centerY = (first.y + second.y) * 0.5f;
    list.SetPlacement(UiPlacement::Safe);
    list.RotatedRectangle((centerX - layout.safeOffsetX) / layout.safeScale,
        (centerY - layout.safeOffsetY) / layout.safeScale,
        length / layout.safeScale, thickness / layout.safeScale,
        std::atan2(dy, dx), color);
}

void DrawProjectedLine(UiDrawList& list, const UiLayout& layout,
    const Matrix4x4& viewProjection, const Vector3& start,
    const Vector3& end, float thickness, UiColor color) {
    ClipPoint first = ProjectClip(start, viewProjection);
    ClipPoint second = ProjectClip(end, viewProjection);
    if (!ClipLine(first, second)) return;
    DrawLine(list, layout, ToScreen(first, layout),
        ToScreen(second, layout), thickness, color);
}

bool ProjectSphere(const UiLayout& layout,
    const Matrix4x4& viewProjection, const Matrix4x4& projection,
    const Vector3& position, float worldRadius,
    ScreenPoint& center, float& radius) {
    const ClipPoint clip = ProjectClip(position, viewProjection);
    if (!IsFinite(clip) || clip.w <= worldRadius ||
        clip.z < 0.0f || clip.z > clip.w) return false;
    center = ToScreen(clip, layout);
    radius = worldRadius * projection.elements[1][1] *
        layout.height * 0.5f / clip.w;
    if (!std::isfinite(radius) || radius <= 0.0f ||
        radius > layout.height * 0.5f ||
        center.x + radius < 0.0f || center.x - radius > layout.width ||
        center.y + radius < 0.0f || center.y - radius > layout.height)
        return false;
    return true;
}

void DrawCircle(UiDrawList& list, const UiLayout& layout,
    ScreenPoint center, float radius, int segments,
    float thickness, UiColor color) {
    for (int index = 0; index < segments; ++index) {
        const float first = static_cast<float>(index) *
            2.0f * std::numbers::pi_v<float> / segments;
        const float second = static_cast<float>(index + 1) *
            2.0f * std::numbers::pi_v<float> / segments;
        DrawLine(list, layout,
            {center.x + std::cos(first) * radius,
                center.y + std::sin(first) * radius},
            {center.x + std::cos(second) * radius,
                center.y + std::sin(second) * radius},
            thickness, color);
    }
}

void DrawPunchCircle(UiDrawList& list, const UiLayout& layout,
    const Matrix4x4& viewProjection, const Matrix4x4& projection,
    const PunchReachHitbox& hitbox, float thickness, UiColor color) {
    ScreenPoint center{};
    float radius = 0.0f;
    if (ProjectSphere(layout, viewProjection, projection,
            hitbox.center, hitbox.radius, center, radius))
        DrawCircle(list, layout, center, radius, 48, thickness, color);
}

struct CoverageRing {
    ScreenPoint center{};
    float radius = 0.0f;
};

void DrawRocketCoverage(UiDrawList& list, const UiLayout& layout,
    const Matrix4x4& viewProjection, const Matrix4x4& projection,
    const Vector3& start, const Vector3& end,
    float thickness, UiColor color) {
    const ClipPoint fullStart = ProjectClip(start, viewProjection);
    const ClipPoint fullEnd = ProjectClip(end, viewProjection);
    ClipPoint clippedStart = fullStart;
    ClipPoint clippedEnd = fullEnd;
    if (!ClipLine(clippedStart, clippedEnd)) return;
    ClipPoint layoutStart = fullStart;
    ClipPoint layoutEnd = fullEnd;
    float depthStart = 0.0f;
    float depthEnd = 1.0f;
    if (!ClipLine(layoutStart, layoutEnd,
            &depthStart, &depthEnd, false)) return;
    const ScreenPoint lineStart = ToScreen(clippedStart, layout);
    const ScreenPoint lineEnd = ToScreen(clippedEnd, layout);
    const float dx = lineEnd.x - lineStart.x;
    const float dy = lineEnd.y - lineStart.y;
    const float length = std::hypot(dx, dy);
    if (length < 1.0f) return;
    std::vector<CoverageRing> rings;
    rings.reserve(kCoverageRingCount);
    // Skip the first two points; space rings before viewport clipping.
    // Perspective-correct interpolation keeps every center on the 3D flight ray.
    for (int sample = 2; sample <= kCoverageRingCount + 1; ++sample) {
        const float screenRatio = static_cast<float>(sample) /
            (kCoverageRingCount + 1);
        const float denominator = (1.0f - screenRatio) * layoutEnd.w +
            screenRatio * layoutStart.w;
        if (denominator <= 0.0f) continue;
        const float localT = screenRatio * layoutStart.w / denominator;
        const float t = depthStart + (depthEnd - depthStart) * localT;
        ScreenPoint center{};
        float radius = 0.0f;
        if (!ProjectSphere(layout, viewProjection, projection,
                Interpolate(start, end, t),
                FirstPersonTuning::kFistRadius, center, radius) ||
            radius < 2.0f) continue;
        rings.push_back({center, radius});
    }
    if (rings.empty()) return;
    color.a *= 0.55f;
    for (const CoverageRing& ring : rings)
        DrawCircle(list, layout, ring.center, ring.radius,
            kCoverageSegments, std::max(1.0f, thickness * 0.5f), color);
    const float perpendicularX = -dy / length;
    const float perpendicularY = dx / length;
    const float startRadius = FirstPersonTuning::kFistRadius *
        projection.elements[1][1] * layout.height * 0.5f /
        clippedStart.w;
    const CoverageRing first = std::isfinite(startRadius) &&
        startRadius <= layout.height * 0.5f
        ? CoverageRing{lineStart, startRadius} : rings.front();
    const CoverageRing& last = rings.back();
    for (const float side : {-1.0f, 1.0f})
        DrawLine(list, layout,
            {first.center.x + perpendicularX * first.radius * side,
                first.center.y + perpendicularY * first.radius * side},
            {last.center.x + perpendicularX * last.radius * side,
                last.center.y + perpendicularY * last.radius * side},
            std::max(1.0f, thickness * 0.5f), color);
}

void DrawCockpitX(UiDrawList& list, const ModelScene& scene,
    const UiLayout& layout, int outputWidth, int outputHeight) {
    const ModelInstance* cockpit = FindModelById(scene, "fullgame_cockpit");
    if (!cockpit) return;
    Matrix4x4 transform{};
    if (!TryBuildModelTransform(scene, *cockpit,
            static_cast<std::uint32_t>(outputWidth),
            static_cast<std::uint32_t>(outputHeight), transform)) return;
    const ClipPoint clip = ProjectClip(kCockpitAimAnchor, transform);
    if (!IsFinite(clip) || clip.w < kMinimumClipW ||
        clip.z < 0.0f || clip.z > clip.w ||
        std::abs(clip.x) > clip.w || std::abs(clip.y) > clip.w) return;
    const ScreenPoint center = ToScreen(clip, layout);
    for (const float horizontal : {-1.0f, 1.0f})
        for (const float vertical : {-1.0f, 1.0f}) {
            const ScreenPoint first{center.x + horizontal * 13.0f,
                center.y + vertical * 13.0f};
            const ScreenPoint second{center.x + horizontal * 23.0f,
                center.y + vertical * 23.0f};
            DrawLine(list, layout, first, second, 4.0f, kBodyOutline);
            DrawLine(list, layout, first, second, 2.0f, kBodyAim);
        }
}
}

AimGuideMode NextAimGuideMode(AimGuideMode mode) {
    switch (mode) {
    case AimGuideMode::CrossAndCoverage: return AimGuideMode::PunchTrajectory;
    case AimGuideMode::PunchTrajectory: return AimGuideMode::RocketCoverage;
    case AimGuideMode::RocketCoverage: return AimGuideMode::Legacy;
    case AimGuideMode::Legacy: return AimGuideMode::CrossAndCoverage;
    }
    return AimGuideMode::CrossAndCoverage;
}

void DrawCombatAimGuide(UiDrawList& list, const FirstPersonGame& player,
    const ModelScene& scene, int outputWidth, int outputHeight,
    AimGuideMode mode, bool thirdPerson,
    const CombatSession* battle, const TutorialSession* tutorial) {
    if (outputWidth <= 0 || outputHeight <= 0) return;
    const UiLayout layout(static_cast<float>(outputWidth),
        static_cast<float>(outputHeight));
    if (mode == AimGuideMode::Legacy) {
        DrawCombatReticle(list);
        if (!thirdPerson)
            DrawCockpitX(list, scene, layout, outputWidth, outputHeight);
        return;
    }
    if (mode == AimGuideMode::CrossAndCoverage && !thirdPerson &&
        !player.IsSystemOffline()) {
        DrawCombatReticle(list);
        DrawCockpitX(list, scene, layout, outputWidth, outputHeight);
    }
    const UltimateState ultimate = player.GetUltimateState();
    if (thirdPerson || player.IsSystemOffline() ||
        (ultimate != UltimateState::Idle &&
            ultimate != UltimateState::Forming)) return;
    Matrix4x4 view{}, projection{};
    if (!TryMakeLookAtLHMatrix(scene.cameraPosition, scene.cameraTarget,
            scene.cameraUp, view) ||
        !TryMakePerspectiveLHMatrix(scene.verticalFovDegrees *
            std::numbers::pi_v<float> / 180.0f,
            static_cast<float>(outputWidth) / outputHeight,
            scene.nearPlane, scene.farPlane, projection)) return;
    const Matrix4x4 viewProjection = MultiplyMatrices(view, projection);
    const float alpha = std::clamp(scene.interpolationAlpha, 0.0f, 1.0f);
    const Vector3 position = Interpolate(
        player.GetPlayer().GetPreviousPosition(),
        player.GetPlayer().GetPosition(), alpha);
    const float yaw = player.GetPlayer().GetBodyYaw();
    const std::array<const PunchArm*, 2> arms{
        &player.GetLeftArm(), &player.GetRightArm()};
    const bool predictContact = ultimate == UltimateState::Idle ||
        (ultimate == UltimateState::Forming &&
            mode == AimGuideMode::CrossAndCoverage);
    const std::vector<RadarContact> contacts = predictContact
        ? CollectRadarContacts(player, battle, tutorial)
        : std::vector<RadarContact>{};
    for (std::size_t side = 0; side < arms.size(); ++side) {
        const PunchArm& arm = *arms[side];
        if (arm.GetState() != PunchArmState::Charging &&
            arm.GetState() != PunchArmState::Charged) continue;
        UiColor tint = side == 0 ? kLeftAim : kRightAim;
        const bool charged = arm.GetState() == PunchArmState::Charged;
        tint.a = charged ? 0.95f : 0.55f;
        const float thickness = charged ? 3.0f : 2.0f;
        if (arm.GetAttackType() == PunchArmAttackType::Punch) {
            if (ultimate != UltimateState::Idle) continue;
            auto hitbox = arm.GetPunchReachHitbox(position, yaw);
            const float previousYaw = player.GetPlayer().GetPreviousBodyYaw();
            const auto previousHitbox = arm.GetPunchReachHitbox(
                player.GetPlayer().GetPreviousPosition(), previousYaw);
            if (hitbox && previousHitbox) {
                hitbox->center = Interpolate(previousHitbox->center,
                    hitbox->center, alpha);
                bool contactDetected = false;
                for (const RadarContact& contact : contacts) {
                    const Vector3 target = Interpolate(contact.previousPosition,
                        contact.position, alpha);
                    if (Collision::Intersects(
                            {hitbox->center, hitbox->radius},
                            {target, contact.radius})) {
                        contactDetected = true;
                        break;
                    }
                }
                if (contactDetected) tint = kPunchContact;
                DrawPunchCircle(list, layout, viewProjection, projection,
                    *hitbox, thickness + (contactDetected ? 1.0f : 0.0f),
                    tint);
            }
        } else if (arm.GetAttackType() == PunchArmAttackType::RocketPunch) {
            const RocketAimTrajectory aim =
                arm.GetRocketAimTrajectory(position, yaw);
            if (aim.damageDistance <= 0.0f ||
                !std::isfinite(aim.damageDistance)) continue;
            if (aim.damageDistance <= kRocketGuideStartOffset) continue;
            const Vector3 displayStart{
                aim.start.x + aim.direction.x * kRocketGuideStartOffset,
                aim.start.y + aim.direction.y * kRocketGuideStartOffset,
                aim.start.z + aim.direction.z * kRocketGuideStartOffset};
            const Vector3 end{
                aim.start.x + aim.direction.x * aim.damageDistance,
                aim.start.y + aim.direction.y * aim.damageDistance,
                aim.start.z + aim.direction.z * aim.damageDistance};
            bool contactDetected = false;
            if (predictContact) {
                for (const RadarContact& contact : contacts) {
                    const Vector3 target = Interpolate(contact.previousPosition,
                        contact.position, alpha);
                    const Collision::SweepHit hit =
                        Collision::SweepSphereAgainstSphere(aim.start,
                            end, FirstPersonTuning::kFistRadius,
                            {target, contact.radius});
                    if (hit.didHit) {
                        contactDetected = true;
                        break;
                    }
                }
                if (contactDetected) {
                    if (mode == AimGuideMode::CrossAndCoverage)
                        tint = kPunchContact;
                    else
                        tint.a = 1.0f;
                }
            }
            if (mode == AimGuideMode::RocketCoverage ||
                mode == AimGuideMode::CrossAndCoverage)
                DrawRocketCoverage(list, layout, viewProjection,
                    projection, displayStart, end,
                    thickness + (contactDetected ? 1.0f : 0.0f),
                    tint);
            else
                DrawProjectedLine(list, layout, viewProjection,
                    displayStart, end,
                    thickness + (contactDetected ? 1.0f : 0.0f),
                    tint);
        }
    }
}
