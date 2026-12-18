#include "World/ShotTargets.h"

#include "Core/Logging/Log.h"
#include "Renderer/Assets/GLTFLoader.h"

#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>

#include <array>
#include <cstdint>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Abomination::World
{
    using Core::LogCategory;
    using Core::LogLevel;

    namespace
    {
        // The models by the start of their name (after the folder); the first that fits wins. Unlisted models are stone.
        // A model with no surface (the bushes) is not hit.
        constexpr std::array<std::pair<std::string_view, std::optional<Surface>>, 20> ModelSurfaces{{
            {"DeadBush", std::nullopt},
            {"BodySack", Surface::Body},
            {"Bush", std::nullopt},
            {"DeadTree", Surface::Wood},
            {"Barrel", Surface::Wood},
            {"Bench", Surface::Wood},
            {"Fence", Surface::Wood},
            {"Crate", Surface::Wood},
            {"Woodpile", Surface::Wood},
            {"Bucket", Surface::Wood},
            {"Cart", Surface::Wood},
            {"Sacks", Surface::Cloth},
            {"Well", Surface::Stone},
            {"Tree", Surface::Wood},
            {"Torch", Surface::Wood},
            {"Bonfire", Surface::Wood},
            {"Brazier", Surface::Metal},
            {"Lantern", Surface::Metal},
            {"Lamppost", Surface::Metal},
            {"Candles", Surface::Cloth},
        }};
    }

    std::optional<Surface> FindSurfaceOfModel(std::string_view modelPath)
    {
        // The name without its folders: "Models/Props/Barrel.glb" -> "Barrel.glb".
        if (const std::size_t slash = modelPath.rfind('/'); slash != std::string_view::npos)
            modelPath.remove_prefix(slash + 1);

        for (const auto& [prefix, surface] : ModelSurfaces)
            if (modelPath.starts_with(prefix))
                return surface;
        return Surface::Stone;
    }

    std::optional<ModelHitTree> BuildModelHitTree(std::span<const ModelPlacement> placements,
                                                  const std::filesystem::path& assetsDirectory)
    {
        std::vector<Baking::Triangle> triangles;
        std::unordered_map<std::string, std::optional<Renderer::ModelData>> models;
        for (const ModelPlacement& placement : placements)
        {
            const std::optional<Surface> surface = FindSurfaceOfModel(placement.modelPath);
            if (!surface.has_value())
                continue;

            // Every file is read once, however many times the model stands.
            auto [place, isNew] = models.try_emplace(placement.modelPath);
            if (isNew)
            {
                std::expected<Renderer::ModelData, std::string> loaded =
                    Renderer::LoadGLTFFile(assetsDirectory / placement.modelPath);
                if (loaded.has_value())
                    place->second = std::move(*loaded);
                else
                    Core::Log::Write(LogCategory::World, LogLevel::Warning, "Shots pass through {}: {}",
                                     placement.modelPath, loaded.error());
            }
            if (!place->second.has_value())
                continue;

            // Every triangle of every part, moved where the model stands.
            const glm::mat4 placementMatrix = Core::CalculateModelMatrix(placement.transform);
            for (const Renderer::ModelPartData& part : place->second->parts)
            {
                const glm::mat4 matrix = placementMatrix * part.transform;
                const auto at = [&](std::uint32_t index)
                { return glm::vec3(matrix * glm::vec4(part.mesh.vertices[index].position, 1.0f)); };
                const std::vector<std::uint32_t>& indices = part.mesh.indices;
                for (std::size_t corner = 0; corner + 2 < indices.size(); corner += 3)
                    triangles.push_back(Baking::Triangle{.a = at(indices[corner]),
                                                         .b = at(indices[corner + 1]),
                                                         .c = at(indices[corner + 2]),
                                                         .id = static_cast<std::uint32_t>(*surface)});
            }
        }

        if (triangles.empty())
            return std::nullopt;
        return ModelHitTree{.triangles = Baking::BoundingVolumeHierarchy(std::move(triangles))};
    }

    TraceResult TraceShot(const ShotTargets& targets, const glm::dvec3& start, const glm::dvec3& end)
    {
        // The walls, then the water and the models if they are nearer.
        TraceResult result = TraceBox(targets.walls, start, end, glm::dvec3(0.0));
        if (const TraceResult water = TraceBox(targets.water, start, end, glm::dvec3(0.0)); water.fraction < result.fraction)
            result = water;

        const double length = glm::length(end - start);
        if (targets.models == nullptr || length < 1e-9)
            return result;
        const glm::vec3 direction(glm::normalize(end - start));
        const std::optional<Baking::RayHit> hit =
            targets.models->triangles.Intersect(glm::vec3(start), direction, static_cast<float>(length * result.fraction));
        if (!hit.has_value())
            return result;

        // The normal of the triangle, from its corners, facing the start of the ray.
        const Baking::Triangle& triangle = targets.models->triangles.GetTriangles()[hit->triangle];
        glm::vec3 normal = glm::cross(triangle.b - triangle.a, triangle.c - triangle.a);
        if (glm::length(normal) < 1e-12f)
            return result;
        normal = glm::normalize(normal);
        if (glm::dot(normal, direction) > 0.0f)
            normal = -normal;

        return TraceResult{
            .fraction = static_cast<double>(hit->distance) / length,
            .endPosition = start + glm::dvec3(direction) * static_cast<double>(hit->distance),
            .hitNormal = glm::dvec3(normal),
            .surface = static_cast<Surface>(triangle.id),
        };
    }
}
