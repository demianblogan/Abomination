#pragma once

#include "Baking/RayTracer.h"
#include "Core/Scene/Transform.h"
#include "World/BrushGrid.h"
#include "World/CollisionTrace.h"
#include "World/Surface.h"

#include <glm/vec3.hpp>

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

// What a pellet or a blade of the axe hits: the walls (the brushes of shots), the water, and the models standing in the
// level (the trees, barrels, crates, benches). The models are not in the brushes: characters bump into boxes of clip
// round them, which shots pass through; a shot hits the triangles of the model itself.
namespace Abomination::World
{
    // The surface a model is made of, by its file ("Models/Props/Barrel.glb": wood), or none for a model shots pass
    // through (the bushes: leaves).
    [[nodiscard]] std::optional<Surface> FindSurfaceOfModel(std::string_view modelPath);

    // A model standing in the level: its file and where it stands.
    struct ModelPlacement
    {
        std::string modelPath;
        Core::Transform transform;
    };

    // The triangles of the models shots hit, in game meters, sorted into a tree of boxes (see
    // Baking::BoundingVolumeHierarchy) for quick rays. The id of every triangle is its Surface.
    struct ModelHitTree
    {
        Baking::BoundingVolumeHierarchy triangles;
    };

    // Reads every model file once (from assetsDirectory: the store of the renderer keeps no triangles) and moves its
    // triangles where each placement stands. Nothing if no model is hit by shots. Slow for a large level: built in the
    // background (see Level::CollectModelHits).
    [[nodiscard]] std::optional<ModelHitTree> BuildModelHitTree(std::span<const ModelPlacement> placements,
                                                                const std::filesystem::path& assetsDirectory);

    // Everything a shot can hit; models nullptr while the tree is being built.
    struct ShotTargets
    {
        BrushSet walls;
        BrushSet water;
        const ModelHitTree* models = nullptr;
    };

    // A ray (a box of size 0) from start to end, stopped by the nearest of the walls, the water and the models. On a
    // model: the normal of its triangle, turned towards start (a triangle is hit from either side), and the surface of
    // the model.
    [[nodiscard]] TraceResult TraceShot(const ShotTargets& targets, const glm::dvec3& start, const glm::dvec3& end);
}
