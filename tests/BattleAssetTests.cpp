#include "Data/BattleAssetCatalog.h"
#include "Data/MeshData.h"
#include "Data/SceneConfig.h"
#include "Data/CombatAltitude.h"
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
    if (!LoadSceneConfig(configDirectory / "battlefield-scene.cfg", config, error)) {
        std::printf("FAIL: %s\n", error.c_str());
        return 1;
    }
    if (!config.relativeCombatHeight) {
        std::puts("FAIL: battlefield heights must be relative");
        return 1;
    }
    CombatAltitude::ResolveScene(config, CombatAltitude::kDefaultOffset);
    if (
        !LoadSceneAssets(modelDirectory, config, meshes, scene, error) ||
        !LoadBattleAssetCatalog(configDirectory / "battle-assets.cfg",
            modelDirectory, meshes, catalog, error)) {
        std::printf("FAIL: %s\n", error.c_str());
        return 1;
    }
    const char* required[] = {"missile_unit", "bomber", "charge_unit", "missile",
        "flame", "floating_bomb", "boss_core", "boss_cone_left", "boss_cone_right",
        "boss_cone_lower", "boss_crystal_spike", "boss_crystal_cube", "ultimate_fist",
        "cockpit", "cockpit_bodyless", "boss_charge_ring"};
    for (const char* key : required) {
        if (catalog.Find(key) == nullptr || catalog.Find(key)->meshIndex >= meshes.size()) {
            std::printf("FAIL: missing battle asset %s\n", key);
            return 1;
        }
    }
    const ModelInstance& fullCockpit = *catalog.Find("cockpit");
    const ModelInstance& bodylessCockpit = *catalog.Find("cockpit_bodyless");
    if (fullCockpit.meshIndex == bodylessCockpit.meshIndex ||
        meshes[fullCockpit.meshIndex].texturePath.filename() != "v2.png" ||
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
    const ModelInstance* leftEndWall = FindModelById(scene, "left_wall_base_end");
    const ModelInstance* rightEndWall = FindModelById(scene, "right_wall_base_end");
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
        rearBoundary->position.z != DefenseLayout::kProjectileMinimumZ ||
        !leftRearWall || !rightRearWall || !leftEndWall || !rightEndWall ||
        leftRearWall->position.x != DefenseLayout::kWallMinimumX ||
        rightRearWall->position.x != DefenseLayout::kWallMaximumX ||
        leftEndWall->position.x != leftRearWall->position.x ||
        rightEndWall->position.x != rightRearWall->position.x) {
        std::puts("FAIL: opened rear battlefield has no visible wall closure");
        return 1;
    }
    if (!base || base->position.x != DefenseLayout::kBasePosition.x ||
        base->position.y != DefenseLayout::kBasePosition.y ||
        base->position.z != DefenseLayout::kBasePosition.z ||
        base->scale != DefenseLayout::kBaseModelScale ||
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
    const auto zBounds = [&](const ModelInstance* model) {
        float minimum = std::numeric_limits<float>::infinity();
        float maximum = -minimum;
        if (model && model->meshIndex < meshes.size()) {
            const float yaw = model->initialYDegrees * std::numbers::pi_v<float> / 180.0f;
            for (const MeshVertex& vertex : meshes[model->meshIndex].vertices) {
                const float z = model->position.z + model->scale *
                    (-std::sin(yaw) * vertex.position[0] +
                        std::cos(yaw) * vertex.position[2]);
                minimum = std::min(minimum, z);
                maximum = std::max(maximum, z);
            }
        }
        return std::pair{minimum, maximum};
    };
    const auto matches = [](float a, float b) { return std::abs(a - b) < 0.001f; };
    const auto touches = [&](const ModelInstance* front, const ModelInstance* back) {
        return matches(zBounds(front).first, zBounds(back).second);
    };
    const auto [baseBack, baseFront] = zBounds(base);
    if (!matches(baseBack, DefenseLayout::kBasePosition.z - DefenseLayout::kBaseRadius) ||
        !matches(baseFront, DefenseLayout::kWallZ - 1.0f) ||
        !touches(FindModelById(scene, "left_wall_0"), leftRearWall) ||
        !touches(FindModelById(scene, "right_wall_0"), rightRearWall) ||
        !touches(leftRearWall, leftEndWall) || !touches(rightRearWall, rightEndWall) ||
        !matches(zBounds(leftEndWall).first, rearBoundary->position.z) ||
        !matches(zBounds(rightEndWall).first, rearBoundary->position.z)) {
        std::puts("FAIL: Base bounds or rear wall seams do not match the battlefield layout");
        return 1;
    }
    for (int index = 0; index < 4; ++index) {
        const std::string number = std::to_string(index);
        const auto* rearFloor = FindModelById(scene, "floor_rear_" + number);
        const auto* baseFloor = FindModelById(scene, "floor_base_" + number);
        const auto* endFloor = FindModelById(scene, "floor_base_end_" + number);
        if (!rearFloor || !baseFloor || !endFloor ||
            baseFloor->position.x != rearFloor->position.x ||
            endFloor->position.x != rearFloor->position.x ||
            !touches(FindModelById(scene, "floor_" + number + "_0"), rearFloor) ||
            !touches(rearFloor, baseFloor) || !touches(baseFloor, endFloor) ||
            !matches(zBounds(endFloor).first, rearBoundary->position.z)) {
            std::puts("FAIL: floor tiles leave gaps or overlaps behind the shield");
            return 1;
        }
    }
    std::printf("PASS: %zu battlefield instances and %zu battle meshes loaded\n",
        scene.models.size(), meshes.size());
    return 0;
}
