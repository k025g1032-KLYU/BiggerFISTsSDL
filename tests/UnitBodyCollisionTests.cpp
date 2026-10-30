#include "Collision/UnitBodyCollision.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace {
using UnitBodyCollision::Body;

Body MakeBody(const char* id, Vector3 previous, Vector3 position,
    float mass = 1.0f) {
    Body body;
    body.id = id;
    body.previous = previous;
    body.position = position;
    body.radius = 1.0f;
    body.mass = mass;
    return body;
}

bool Separated(const Body& a, const Body& b, float tolerance = 0.01f) {
    return std::sqrt(UnitBodyCollision::HorizontalDistanceSquared(
        a.position, b.position)) + tolerance >=
        UnitBodyCollision::RequiredHorizontalDistance(a, b,
            a.position, b.position);
}

bool Check(bool condition, const char* name) {
    if (!condition) std::printf("FAIL: %s\n", name);
    return condition;
}
}

int main() {
    {
        std::vector<Body> bodies{
            MakeBody("a", {-4, 4, 0}, {4, 4, 0}),
            MakeBody("b", {4, 4, 0}, {-4, 4, 0})};
        UnitBodyCollision::Resolve(bodies, 1.0f / 60.0f, 2.5f);
        if (!Check(Separated(bodies[0], bodies[1]) &&
                bodies[0].position.x < bodies[1].position.x,
                "fast opposing sweeps cannot cross")) return 1;
    }
    {
        std::vector<Body> bodies{
            MakeBody("heavy", {-3, 4, 0}, {0, 4, 0}, 6),
            MakeBody("light", {0, 4, 0}, {0, 4, 0}, 1)};
        UnitBodyCollision::Resolve(bodies, 1.0f / 60.0f, 2.5f);
        if (!Check(Separated(bodies[0], bodies[1]) &&
                std::abs(bodies[1].position.x) >
                    std::abs(bodies[0].position.x),
                "lighter unit yields more")) return 1;
    }
    {
        std::vector<Body> bodies{
            MakeBody("a", {-3, 4, -1}, {3, 4, 1}),
            MakeBody("b", {0, 4, 0}, {0, 4, 0})};
        UnitBodyCollision::Resolve(bodies, 1.0f / 60.0f, 2.5f);
        if (!Check(Separated(bodies[0], bodies[1]) &&
                bodies[0].position.z > -0.5f,
                "diagonal contact retains tangential motion")) return 1;
    }
    {
        std::vector<Body> bodies{
            MakeBody("a", {0, 4, 0}, {0, 4, 0}, 6),
            MakeBody("b", {0, 4, 0}, {0, 4, 0}, 1),
            MakeBody("c", {0, 4, 0}, {0, 4, 0}, 1)};
        UnitBodyCollision::Resolve(bodies, 1.0f / 60.0f, 2.5f);
        if (!Check(Separated(bodies[0], bodies[1]) &&
                Separated(bodies[0], bodies[2]) &&
                Separated(bodies[1], bodies[2]),
                "three overlapping units separate deterministically")) return 1;
    }
    {
        std::vector<Body> bodies{
            MakeBody("a", {0, 4, 0}, {0, 4, 0}),
            MakeBody("b", {0, 7, 0}, {0, 7, 0})};
        UnitBodyCollision::Resolve(bodies, 1.0f / 60.0f, 2.5f);
        if (!Check(bodies[0].position.x == 0 &&
                bodies[1].position.x == 0,
                "vertically separated units do not push")) return 1;
    }
    {
        std::vector<Body> bodies{
            MakeBody("a", {-22, 4, 0}, {-23.5f, 4, 0}, 1),
            MakeBody("b", {-21, 4, 0}, {-22, 4, 0}, 6)};
        UnitBodyCollision::Resolve(bodies, 1.0f / 60.0f, 2.5f);
        if (!Check(Separated(bodies[0], bodies[1]) &&
                bodies[0].position.x >= -23.0f,
                "pinned unit transfers separation")) return 1;
    }
    {
        Body body = MakeBody("base", {0, 4, -12}, {0, 4, -22});
        body.minimumZ = -24;
        body.baseCenter = {0, 0, -24};
        body.baseClearance = 8;
        std::vector<Body> bodies{body};
        UnitBodyCollision::Resolve(bodies, 1.0f / 60.0f, 2.5f);
        if (!Check(bodies[0].position.z >= -16,
                "Base exclusion constrains units")) return 1;
    }
    std::puts("Unit body collision tests passed");
    return 0;
}
