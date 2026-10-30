#pragma once

#include "Collision/Collision.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace UnitBodyCollision {

struct Body {
    std::string id;
    Vector3 previous{};
    Vector3 position{};
    float radius = 0.0f;
    float mass = 1.0f;
    float minimumX = -24.0f;
    float maximumX = 24.0f;
    float minimumZ = -16.0f;
    float maximumZ = 42.0f;
    Vector3 baseCenter{};
    float baseClearance = 0.0f;
    Vector3 contactVelocity{};
};

inline float HorizontalDistanceSquared(const Vector3& a, const Vector3& b) {
    const float x = a.x - b.x;
    const float z = a.z - b.z;
    return x * x + z * z;
}

inline Vector3 Constrain(const Body& body, Vector3 position) {
    position.x = std::clamp(position.x, body.minimumX + body.radius,
        body.maximumX - body.radius);
    position.z = std::clamp(position.z, body.minimumZ + body.radius,
        body.maximumZ - body.radius);
    if (body.baseClearance > 0.0f) {
        float x = position.x - body.baseCenter.x;
        float z = position.z - body.baseCenter.z;
        float distance = std::hypot(x, z);
        if (distance < body.baseClearance) {
            if (distance < 0.0001f) {
                x = body.previous.x - body.baseCenter.x;
                z = body.previous.z - body.baseCenter.z;
                distance = std::hypot(x, z);
            }
            if (distance < 0.0001f) {
                x = 0.0f;
                z = 1.0f;
                distance = 1.0f;
            }
            position.x = body.baseCenter.x + x / distance * body.baseClearance;
            position.z = body.baseCenter.z + z / distance * body.baseClearance;
            position.x = std::clamp(position.x, body.minimumX + body.radius,
                body.maximumX - body.radius);
            position.z = std::clamp(position.z, body.minimumZ + body.radius,
                body.maximumZ - body.radius);
        }
    }
    return position;
}

inline Vector3 Normal(const Body& a, const Body& b,
    const Vector3& aPosition, const Vector3& bPosition) {
    const float x = aPosition.x - bPosition.x;
    const float z = aPosition.z - bPosition.z;
    const float length = std::hypot(x, z);
    if (length > 0.0001f) return {x / length, 0.0f, z / length};
    const float oldX = a.previous.x - b.previous.x;
    const float oldZ = a.previous.z - b.previous.z;
    const float oldLength = std::hypot(oldX, oldZ);
    if (oldLength > 0.0001f)
        return {oldX / oldLength, 0.0f, oldZ / oldLength};
    return a.id < b.id ? Vector3{-1.0f, 0.0f, 0.0f}
                       : Vector3{1.0f, 0.0f, 0.0f};
}

inline float RequiredHorizontalDistance(const Body& a, const Body& b,
    const Vector3& aPosition, const Vector3& bPosition) {
    const float vertical = aPosition.y - bPosition.y;
    const float combined = a.radius + b.radius;
    return std::sqrt(std::max(0.0f, combined * combined - vertical * vertical));
}

inline void Separate(Body& a, Body& b, float seconds = 0.0f,
    float maxInertiaSpeed = 0.0f) {
    const float required = RequiredHorizontalDistance(a, b,
        a.position, b.position);
    const float distance = std::sqrt(HorizontalDistanceSquared(
        a.position, b.position));
    if (required <= 0.0f || distance >= required - 0.0001f) return;
    const Vector3 normal = Normal(a, b, a.position, b.position);
    const float penetration = required - distance + 0.0001f;
    const float aShare = b.mass / (a.mass + b.mass);
    const Vector3 beforeA = a.position;
    const Vector3 beforeB = b.position;
    a.position = Constrain(a, {beforeA.x + normal.x * penetration * aShare,
        beforeA.y, beforeA.z + normal.z * penetration * aShare});
    b.position = Constrain(b, {beforeB.x - normal.x * penetration * (1.0f - aShare),
        beforeB.y, beforeB.z - normal.z * penetration * (1.0f - aShare)});
    // A pinned body transfers its unused part of the separation to the other.
    const float gainedA = (a.position.x - beforeA.x) * normal.x +
        (a.position.z - beforeA.z) * normal.z;
    const float gainedB = -(b.position.x - beforeB.x) * normal.x -
        (b.position.z - beforeB.z) * normal.z;
    if (gainedA + gainedB < penetration - 0.0002f) {
        const float missing = penetration - gainedA - gainedB;
        if (gainedA < penetration * aShare - 0.0001f) {
            b.position = Constrain(b, {b.position.x - normal.x * missing,
                b.position.y, b.position.z - normal.z * missing});
        } else {
            a.position = Constrain(a, {a.position.x + normal.x * missing,
                a.position.y, a.position.z + normal.z * missing});
        }
    }
    if (seconds > 0.0f && maxInertiaSpeed > 0.0f) {
        Body& lighter = a.mass <= b.mass ? a : b;
        const Vector3& before = &lighter == &a ? beforeA : beforeB;
        const float pushX = lighter.position.x - before.x;
        const float pushZ = lighter.position.z - before.z;
        const float pushDistance = std::hypot(pushX, pushZ);
        const float currentSpeed = std::hypot(lighter.contactVelocity.x,
            lighter.contactVelocity.z);
        if (pushDistance > 0.0001f && pushDistance / seconds > currentSpeed) {
            const float speed = std::min(pushDistance / seconds, maxInertiaSpeed);
            lighter.contactVelocity = {pushX / pushDistance * speed, 0.0f,
                pushZ / pushDistance * speed};
        }
    }
}

inline void Resolve(std::vector<Body>& bodies, float seconds,
    float maxInertiaSpeed) {
    // Sweep in 3D, then separate in XZ so deployment and jump heights stay timed.
    std::sort(bodies.begin(), bodies.end(), [](const Body& a, const Body& b) {
        return a.id < b.id;
    });
    for (Body& body : bodies) body.position = Constrain(body, body.position);
    for (std::size_t i = 0; i < bodies.size(); ++i) {
        for (std::size_t j = i + 1; j < bodies.size(); ++j) {
            Body& a = bodies[i];
            Body& b = bodies[j];
            const float initialRadius = RequiredHorizontalDistance(a, b,
                a.previous, b.previous);
            if (HorizontalDistanceSquared(a.previous, b.previous) <
                initialRadius * initialRadius - 0.0001f) continue;
            const auto hit = Collision::SweepSphereAgainstMovingSphere(
                a.previous, a.position, a.radius,
                b.previous, b.position, b.radius);
            if (!hit.didHit || hit.time >= 1.0f) continue;
            const float t = std::clamp(hit.time, 0.0f, 1.0f);
            const Vector3 atA{a.previous.x + (a.position.x - a.previous.x) * t,
                a.previous.y + (a.position.y - a.previous.y) * t,
                a.previous.z + (a.position.z - a.previous.z) * t};
            const Vector3 atB{b.previous.x + (b.position.x - b.previous.x) * t,
                b.previous.y + (b.position.y - b.previous.y) * t,
                b.previous.z + (b.position.z - b.previous.z) * t};
            const Vector3 normal = Normal(a, b, atA, atB);
            const Vector3 remainderA{a.position.x - atA.x, 0.0f,
                a.position.z - atA.z};
            const Vector3 remainderB{b.position.x - atB.x, 0.0f,
                b.position.z - atB.z};
            const float inward = (remainderA.x - remainderB.x) * normal.x +
                (remainderA.z - remainderB.z) * normal.z;
            if (inward >= -0.00001f) continue;
            const float aShare = b.mass / (a.mass + b.mass);
            const Vector3 desiredA = a.position;
            const Vector3 desiredB = b.position;
            a.position = Constrain(a, {desiredA.x - inward * normal.x * aShare,
                desiredA.y, desiredA.z - inward * normal.z * aShare});
            b.position = Constrain(b, {desiredB.x + inward * normal.x * (1.0f - aShare),
                desiredB.y, desiredB.z + inward * normal.z * (1.0f - aShare)});
            Separate(a, b, seconds, maxInertiaSpeed);
            if (seconds > 0.0f && maxInertiaSpeed > 0.0f) {
                Body& lighter = a.mass <= b.mass ? a : b;
                const Vector3 pushed = &lighter == &a
                    ? Vector3{a.position.x - desiredA.x, 0.0f,
                        a.position.z - desiredA.z}
                    : Vector3{b.position.x - desiredB.x, 0.0f,
                        b.position.z - desiredB.z};
                const float speed = std::hypot(pushed.x, pushed.z) / seconds;
                if (speed > 0.0001f) {
                    const float capped = std::min(speed, maxInertiaSpeed);
                    lighter.contactVelocity = {pushed.x / (speed * seconds) * capped,
                        0.0f, pushed.z / (speed * seconds) * capped};
                }
            }
        }
    }
    for (int pass = 0; pass < 8; ++pass) {
        for (std::size_t i = 0; i < bodies.size(); ++i)
            for (std::size_t j = i + 1; j < bodies.size(); ++j)
                Separate(bodies[i], bodies[j], seconds, maxInertiaSpeed);
    }
}
}
