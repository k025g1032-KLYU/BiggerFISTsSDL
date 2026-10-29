#include "Collision/Collision.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Collision {
namespace {
bool IsValid(const Sphere& sphere) {
    return std::isfinite(sphere.center.x) && std::isfinite(sphere.center.y) &&
        std::isfinite(sphere.center.z) && std::isfinite(sphere.radius) &&
        sphere.radius >= 0.0f;
}

float Dot(const Vector3& first, const Vector3& second) {
    return first.x * second.x + first.y * second.y + first.z * second.z;
}
}

bool Intersects(const Sphere& first, const Sphere& second) {
    if (!IsValid(first) || !IsValid(second)) {
        return false;
    }
    const Vector3 difference{
        first.center.x - second.center.x,
        first.center.y - second.center.y,
        first.center.z - second.center.z
    };
    const float radiusSum = first.radius + second.radius;
    return Dot(difference, difference) <= radiusSum * radiusSum;
}

SweepHit SweepSphereAgainstSphere(const Vector3& start, const Vector3& end,
    float movingRadius, const Sphere& target) {
    if (!IsValid({start, movingRadius}) || !IsValid({end, movingRadius}) ||
        !IsValid(target)) {
        return {};
    }
    const Vector3 fromTarget{
        start.x - target.center.x,
        start.y - target.center.y,
        start.z - target.center.z
    };
    const Vector3 movement{
        end.x - start.x,
        end.y - start.y,
        end.z - start.z
    };
    const float radiusSum = movingRadius + target.radius;
    const float c = Dot(fromTarget, fromTarget) - radiusSum * radiusSum;
    if (c <= 0.0f) {
        return {true, 0.0f};
    }
    const float a = Dot(movement, movement);
    if (a <= 0.000000000001f) {
        return {};
    }
    const float b = Dot(fromTarget, movement);
    const float discriminant = b * b - a * c;
    if (discriminant < 0.0f) {
        return {};
    }
    const float time = (-b - std::sqrt(discriminant)) / a;
    if (time < 0.0f || time > 1.0f) {
        return {};
    }
    return {true, std::clamp(time, 0.0f, 1.0f)};
}

SweepHit SweepSphereAgainstMovingSphere(const Vector3& movingStart,
    const Vector3& movingEnd, float movingRadius,
    const Vector3& targetStart, const Vector3& targetEnd, float targetRadius) {
    const Vector3 relativeStart{movingStart.x - targetStart.x,
        movingStart.y - targetStart.y, movingStart.z - targetStart.z};
    const Vector3 relativeEnd{movingEnd.x - targetEnd.x,
        movingEnd.y - targetEnd.y, movingEnd.z - targetEnd.z};
    return SweepSphereAgainstSphere(relativeStart, relativeEnd,
        movingRadius, {{}, targetRadius});
}

SweepHit SweepSphereAgainstExpandingSphere(const Vector3& start,
    const Vector3& end, float movingRadius, const Vector3& center,
    float previousRadius, float currentRadius) {
    if (!IsValid({start, movingRadius}) || !IsValid({end, movingRadius}) ||
        !IsValid({center, previousRadius}) || !std::isfinite(currentRadius) ||
        currentRadius < previousRadius) return {};

    const Vector3 offset{start.x - center.x, start.y - center.y,
        start.z - center.z};
    const Vector3 movement{end.x - start.x, end.y - start.y,
        end.z - start.z};
    const float initialReach = previousRadius + movingRadius;
    const float growth = currentRadius - previousRadius;
    const float c = Dot(offset, offset) - initialReach * initialReach;
    if (c <= 0.0f) return {true, 0.0f};
    const float a = Dot(movement, movement) - growth * growth;
    const float b = 2.0f * (Dot(offset, movement) - initialReach * growth);
    if (std::abs(a) < 0.000001f) {
        if (b >= 0.0f) return {};
        const float time = -c / b;
        return time <= 1.0f ? SweepHit{true, time} : SweepHit{};
    }
    const float discriminant = b * b - 4.0f * a * c;
    if (discriminant < 0.0f) return {};
    const float root = std::sqrt(discriminant);
    const float first = (-b - root) / (2.0f * a);
    const float second = (-b + root) / (2.0f * a);
    float time = std::numeric_limits<float>::infinity();
    if (first >= 0.0f && first <= 1.0f) time = first;
    if (second >= 0.0f && second <= 1.0f) time = std::min(time, second);
    return std::isfinite(time) ? SweepHit{true, time} : SweepHit{};
}

SweepHit SweepSphereAgainstVerticalRectangle(const Vector3& start,
    const Vector3& end, float movingRadius, float planeZ,
    float minimumX, float maximumX, float minimumY, float maximumY) {
    if (!IsValid({start, movingRadius}) || !IsValid({end, movingRadius}) ||
        !std::isfinite(planeZ) || !std::isfinite(minimumX) ||
        !std::isfinite(maximumX) || !std::isfinite(minimumY) ||
        !std::isfinite(maximumY) || minimumX > maximumX ||
        minimumY > maximumY || end.z >= start.z || start.z < planeZ) return {};
    const float contactZ = planeZ + movingRadius;
    if (end.z > contactZ) return {};
    const float time = start.z <= contactZ ? 0.0f :
        (contactZ - start.z) / (end.z - start.z);
    const float contactX = start.x + (end.x - start.x) * time;
    const float contactY = start.y + (end.y - start.y) * time;
    if (contactX < minimumX - movingRadius ||
        contactX > maximumX + movingRadius ||
        contactY < minimumY - movingRadius ||
        contactY > maximumY + movingRadius) return {};
    return {true, time};
}
}
