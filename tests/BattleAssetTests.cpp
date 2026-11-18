#include "Data/BattleAssetCatalog.h"
#include "Data/MeshData.h"
#include "Data/SceneConfig.h"
#include "Data/SceneLoader.h"
#include "World/DefenseLayout.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <limits>
#include <numbers>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    if (argc != 3) {
        std::puts("FAIL: expected config and model directories");
        return 1;
    }
    const std::filesystem::path configDirectory = argv[1];
    const std::filesystem::path modelDirectory = argv[2];
    SceneConfig config;
    ModelScene scene;
    std::vector<MeshData> meshes;
    BattleAssetCatalog catalog;
    std::string error;
    if (!LoadSceneConfig(configDirectory / "battlefield-scene.cfg", config, error) ||
        !LoadSceneAssets(modelDirectory, config, meshes, scene, error) ||
        !LoadBattleAssetCatalog(configDirectory / "battle-assets.cfg",
            modelDirectory, meshes, catalog, error)) {
        std::printf("FAIL: %s\n", error.c_str());
        return 1;
    }
    const char* required[] = {"missile_unit", "bomber", "charge_unit", "missile",
        "flame", "floating_bomb", "boss_core", "boss_cone_left", "boss_cone_right",
        "boss_cone_lower", "boss_crystal_spike", "boss_crystal_cube", "ultimate_fist",
        "cockpit", "cockpit_bodyless"};
    for (const char* key : required) {
        if (catalog.Find(key) == nullptr || catalog.Find(key)->meshIndex >= meshes.size()) {
            std::printf("FAIL: missing battle asset %s\n", key);
            return 1;
        }
    }
    const ModelInstance& fullCockpit = *catalog.Find("cockpit");
    const ModelInstance& bodylessCockpit = *catalog.Find("cockpit_bodyless");
    if (fullCockpit.meshIndex == bodylessCockpit.meshIndex ||
        meshes[fullCockpit.meshIndex].texturePath.filename() != "v4.png" ||
        meshes[bodylessCockpit.meshIndex].texturePath.filename() != "v4.png" ||
        meshes[fullCockpit.meshIndex].indices.size() <=
            meshes[bodylessCockpit.meshIndex].indices.size() ||
        fullCockpit.scaleAxes.x != 2.4f ||
        fullCockpit.scaleAxes.y != 1.8f ||
        fullCockpit.scaleAxes.z != 2.8f ||
        fullCockpit.scaleAxes.x != bodylessCockpit.scaleAxes.x ||
        fullCockpit.scaleAxes.y != bodylessCockpit.scaleAxes.y ||
        fullCockpit.scaleAxes.z != bodylessCockpit.scaleAxes.z ||
        fullCockpit.position.x != 0.0f ||
        fullCockpit.position.y != 0.0f ||
        fullCockpit.position.z != 0.0f ||
        bodylessCockpit.position.x != 0.0f ||
        bodylessCockpit.position.y != 0.0f ||
        bodylessCockpit.position.z != 0.0f) {
        std::puts("FAIL: cockpit variants must keep the same authored pose");
        return 1;
    }
    if (catalog.Find("missile_unit")->scaleAxes.x != 0.9f ||
        catalog.Find("bomber")->scaleAxes.x != 1.1f ||
        catalog.Find("boss_crystal_spike")->scaleAxes.x != 1.3f ||
        catalog.Find("boss_crystal_cube")->scaleAxes.x != 1.15f ||
        catalog.Find("boss_core")->modelCenter.x != 0.0f ||
        catalog.Find("boss_core")->rotationXDegreesPerSecond != 0.0f ||
        catalog.Find("boss_core")->rotationYDegreesPerSecond != 0.0f ||
        catalog.Find("missile_unit")->rotationYDegreesPerSecond != 0.0f) {
        std::puts("FAIL: original asset poses or authored origins were not loaded");
        return 1;
    }
    for (const char* key : {"body", "cloud", "tutorial_banner",
            "shield_one", "shield_two", "shield_three", "explosion_flash",
            "explosion_fire", "explosion_smoke"}) {
        if (catalog.Find(key) == nullptr) {
            std::printf("FAIL: missing original model %s\n", key);
            return 1;
        }
    }
    const ModelInstance* frontWall = FindModelById(scene, "front_wall");
    const ModelInstance* rearBoundary = FindModelById(scene, "rear_boundary");
    const ModelInstance* leftRearWall = FindModelById(scene, "left_wall_rear");
    const ModelInstance* rightRearWall = FindModelById(scene, "right_wall_rear");
    const ModelInstance* base = FindModelById(scene, "research_institute");
    const ModelInstance* generator = FindModelById(scene, "defense_generator");
    const auto generatorConfig = std::find_if(config.models.begin(),
        config.models.end(), [](const SceneModelConfig& model) {
            return model.id == "defense_generator";
        });
    if (!frontWall || !frontWall->transparent ||
        frontWall->position.z != -16.0f ||
        scene.models.size() < 33 || meshes.size() < 23) {
        std::printf("FAIL: battlefield or model catalog is incomplete: %zu instances, %zu meshes\n",
            scene.models.size(), meshes.size());
        return 1;
    }
    if (!rearBoundary ||
        rearBoundary->position.z >= DefenseLayout::kRearBoundaryZ ||
        !leftRearWall || !rightRearWall ||
        leftRearWall->position.x != DefenseLayout::kWallMinimumX ||
        rightRearWall->position.x != DefenseLayout::kWallMaximumX) {
        std::puts("FAIL: opened rear battlefield has no visible wall closure");
        return 1;
    }
    for (int index = 0; index < 4; ++index) {
        const ModelInstance* floor = FindModelById(scene,
            "floor_rear_" + std::to_string(index));
        if (!floor || floor->position.z >= DefenseLayout::kWallZ) {
            std::puts("FAIL: opened rear battlefield has no floor coverage");
            return 1;
        }
    }
    if (!base || base->position.x != DefenseLayout::kBasePosition.x ||
        base->position.y != DefenseLayout::kBasePosition.y ||
        base->position.z != DefenseLayout::kBasePosition.z ||
        !generator || generatorConfig == config.models.end() ||
        generatorConfig->relativeObjPath != "BaseShield/BaseShieldGame.obj" ||
        generator->scale != 1.0f ||
        generator->position.x != DefenseLayout::kGeneratorPosition.x ||
        generator->position.y != DefenseLayout::kGeneratorPosition.y ||
        generator->position.z != DefenseLayout::kGeneratorPosition.z ||
        generator->position.z != frontWall->position.z ||
        generator->initialYDegrees != 90.0f) {
        std::puts("FAIL: Base or defense generator placement does not match the wall prototype");
        return 1;
    }
    constexpr float sideWallZ[] = {-10.0f, 13.0f, 36.0f};
    for (int index = 0; index < 3; ++index) {
        const ModelInstance* leftWall = FindModelById(scene, "left_wall_" + std::to_string(index));
        const ModelInstance* rightWall = FindModelById(scene, "right_wall_" + std::to_string(index));
        if (!leftWall || !rightWall ||
            leftWall->position.x != -24.0f || rightWall->position.x != 24.0f ||
            leftWall->position.z != sideWallZ[index] || rightWall->position.z != sideWallZ[index]) {
            std::printf("FAIL: side wall tile %d does not match the original centered layout\n", index);
            return 1;
        }
    }
    const auto touchesWithoutOverlap = [&](const ModelInstance* oldWall,
        const ModelInstance* newWall) {
        if (!oldWall || !newWall ||
            oldWall->meshIndex >= meshes.size() ||
            newWall->meshIndex >= meshes.size() ||
            meshes[oldWall->meshIndex].vertices.empty() ||
            meshes[newWall->meshIndex].vertices.empty()) return false;
        const auto zBounds = [&](const ModelInstance* wall) {
            float minimum = std::numeric_limits<float>::max();
            float maximum = std::numeric_limits<float>::lowest();
            for (const MeshVertex& vertex : meshes[wall->meshIndex].vertices) {
                minimum = std::min(minimum, vertex.position[0]);
                maximum = std::max(maximum, vertex.position[0]);
            }
            const float axisZ = -std::sin(wall->initialYDegrees *
                std::numbers::pi_v<float> / 180.0f);
            const float first = wall->position.z +
                minimum * wall->scale * axisZ;
            const float second = wall->position.z +
                maximum * wall->scale * axisZ;
            return std::pair{std::min(first, second),
                std::max(first, second)};
        };
        const auto [oldNearEnd, oldFarEnd] = zBounds(oldWall);
        const auto [newNearEnd, newFarEnd] = zBounds(newWall);
        return oldNearEnd <= oldFarEnd && newNearEnd <= newFarEnd &&
            std::abs(oldNearEnd - newFarEnd) < 0.001f &&
            newNearEnd < rearBoundary->position.z;
    };
    if (!touchesWithoutOverlap(FindModelById(scene, "left_wall_0"),
            leftRearWall) ||
        !touchesWithoutOverlap(FindModelById(scene, "right_wall_0"),
            rightRearWall)) {
        std::puts("FAIL: rear side walls overlap or leave a gap at the existing wall seam");
        return 1;
    }
    std::printf("PASS: %zu battlefield instances and %zu battle meshes loaded\n",
        scene.models.size(), meshes.size());
    return 0;
}
