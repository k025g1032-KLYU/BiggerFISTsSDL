#pragma once

#include "Math/MathTypes.h"

namespace Collision {

struct Sphere {
    Vector3 center{};
    float radius = 0.0f;
};

struct SweepHit {
    bool didHit = false;
    float time = 0.0f;
};

bool Intersects(const Sphere& first, const Sphere& second);
SweepHit SweepSphereAgainstSphere(const Vector3& start, const Vector3& end,
    float movingRadius, const Sphere& target);
SweepHit SweepSphereAgainstMovingSphere(const Vector3& movingStart,
    const Vector3& movingEnd, float movingRadius,
    const Vector3& targetStart, const Vector3& targetEnd, float targetRadius);
SweepHit SweepSphereAgainstExpandingSphere(const Vector3& start,
    const Vector3& end, float movingRadius, const Vector3& center,
    float previousRadius, float currentRadius);
SweepHit SweepSphereAgainstVerticalRectangle(const Vector3& start,
    const Vector3& end, float movingRadius, float planeZ,
    float minimumX, float maximumX, float minimumY, float maximumY);

}
