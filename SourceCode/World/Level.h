#pragma once

#include "Navigation/NavMesh.h"
#include "Renderer/Assets/RenderAssets.h"
#include "Renderer/Fog.h"
#include "Renderer/Light.h"
#include "Renderer/ReflectionProbes.h"
#include "Core/Scene/Transform.h"
#include "World/BrushGrid.h"
#include "World/CollisionBrush.h"
#include "World/LevelMesh.h"
#include "World/MapData.h"
#include "World/MonsterStart.h"
#include "World/PickupStart.h"
#include "World/PlayerStart.h"
#include "World/ShotTargets.h"

#include <entt/entt.hpp>
#include <glm/vec4.hpp>

#include <expected>
#include <functional>
#include <future>
#include <optional>
#include <string>
#include <vector>

namespace Abomination::World
{
    // A loaded level: the entities that draw its static geometry, its collision brushes, where the player starts and
    // numbers about it. Created from a parsed map by Create(), removed by Unload().
    //
    // The level puts its entities into a registry and its assets into stores that the application owns, not the level.
    // So it cannot clean up in its destructor (the registry may already be gone by then): Unload() is called explicitly
    // before the level is replaced. A default-constructed level is empty.
    class Level
    {
    public:
        // Creates the level of a parsed map:
        //   - the world (worldspawn): its brushes become one mesh per texture, stored in the mesh store under
        //     "mapPath#textureName", and one entity draws each of them (together they play the part of entity 0, the
        //     world, in Quake). Textures and meshes go to the Level lifetime group;
        //   - the models (misc_model): one entity each, with the model file of the "model" property at the origin of the
        //     map entity, turned by its angle; the model goes to the Level lifetime group;
        //   - the player start (info_player_start): not an entity, its position and angle are kept;
        //   - the monsters (monster_dog, ...): not entities either, only their places are kept for the Gameplay module;
        //   - what can be picked up (pickup_shells, ...): like the monsters, only the places.
        // Problems (no world, no player start) are logged; the level is then partly or fully empty.
        // reportProgress, if given, is called after every step with how much is done (0..1), so the loading screen can be
        // drawn between the steps (OpenGL works only on this thread: the level cannot load on another one).
        [[nodiscard]] static Level Create(entt::registry& registry, Renderer::RenderAssets& assets, const MapData& map,
                                          const std::string& mapPath,
                                          const std::function<void(float)>& reportProgress = nullptr);

        // Destroys the entities of the level and removes every asset of the Level lifetime group (its textures and
        // meshes) from video memory. Global assets (shaders) stay. The level becomes empty.
        void Unload(entt::registry& registry, Renderer::RenderAssets& assets);

        [[nodiscard]] const PlayerStart& GetPlayerStart() const noexcept;

        // Moves the start of the player (see LaunchOptions::startPlace): where they appear and respawn.
        void SetPlayerStart(const PlayerStart& start) noexcept;
        [[nodiscard]] const LevelMeshStatistics& GetStatistics() const noexcept;

        // Where the monsters of the map stand (see MonsterStart).
        [[nodiscard]] const std::vector<MonsterStart>& GetMonsterStarts() const noexcept;

        // Where the things to pick up lie (see PickupStart).
        [[nodiscard]] const std::vector<PickupStart>& GetPickupStarts() const noexcept;

        // The solid brushes of the world that characters collide with, clip included (see CollisionBrush, IsClipBrush),
        // with their grid (see BrushGrid). Valid as long as the level is.
        [[nodiscard]] BrushSet GetCollisionBrushes() const noexcept;

        // The brushes that stop shots, shells and sight: all but clip; with their grid.
        [[nodiscard]] BrushSet GetShotBrushes() const noexcept;

        // The brushes of the water (func_water, see LevelWater.h): neither solid nor in the shot brushes, only for what
        // hits the water itself (the axe). Without a grid: there are few.
        [[nodiscard]] BrushSet GetWaterBrushes() const noexcept;

        // Places on the open water (see FindOpenWater); empty without water.
        [[nodiscard]] std::span<const glm::vec3> GetOpenWater() const noexcept { return m_openWater; }

        // The navmesh of the world, built for the size of the dog; nullptr while it is still being built (see
        // CollectNavMesh) or if it could not be built (logged).
        [[nodiscard]] const Navigation::NavMesh* GetNavMesh() const noexcept;

        // The navmesh takes seconds to build for a large level, so Create() builds it on a thread of its own and the game
        // starts at once. CollectNavMesh takes it when it is done (called every tick, it costs nothing before and after);
        // FinishNavMesh waits for it (the benchmark, whose dogs must behave the same in every run).
        void CollectNavMesh();
        void FinishNavMesh();

        // What shots hit in the level (see ShotTargets): the brushes of shots, the water and the models. The tree of the
        // models is built in the background like the navmesh (CollectModelHits takes it, every tick; FinishModelHits
        // waits for it); until then shots pass through the models.
        [[nodiscard]] ShotTargets GetShotTargets() const noexcept;
        void CollectModelHits();
        void FinishModelHits();

        // The sun of the map (see ReadMapSun): shown by the sky, baked into the lightmaps.
        [[nodiscard]] const Renderer::Sun& GetSun() const noexcept;

        // The same sun to change: the Lighting window moves it to try other light before it is baked (the map keeps its
        // own until it is edited).
        [[nodiscard]] Renderer::Sun& GetSun() noexcept;

        // The fog of the map (see ReadMapFog).
        [[nodiscard]] const Renderer::Fog& GetFog() const noexcept;

        // Where the fine light probes stand, if the map says ("_probe_area" of the worldspawn: x0 y0 x1 y1 in map units;
        // see Baking::BakeScene::fineProbeArea).
        [[nodiscard]] const std::optional<glm::dvec4>& GetProbeArea() const noexcept;

        // The reflection probes of the map (env_reflection, see World::ReadMapReflectionProbe), in the order of the map.
        [[nodiscard]] const std::vector<Renderer::ReflectionProbePlacement>& GetReflectionProbes() const noexcept;

        // Where every face of the level (but the sky) lies in the lightmap (see BuildLightmapAtlas).
        [[nodiscard]] const LightmapAtlas& GetLightmapAtlas() const noexcept;

        // The faces of the sky brushes in map units: the baker lets the sun in where a ray reaches one.
        [[nodiscard]] const std::vector<Core::ConvexPolygon>& GetSkyPolygons() const noexcept;

        // The puddles of rain, for the reflections of the creatures in them.
        [[nodiscard]] const std::vector<Renderer::PuddleMirror>& GetPuddles() const noexcept { return m_puddles; }

        // The light entities of the fires of the level, in the order of ReadMapFires: fire number k of a face (see
        // LightmapFace::fires) is the light of entity k.
        [[nodiscard]] const std::vector<entt::entity>& GetFireLights() const noexcept;

        // A model standing in the level (misc_model): the file of the model and where it stands.
        using PlacedModel = ModelPlacement;

        // The models standing in the level (the dead trees, the bushes): the baker lets them cast shadows (see
        // Application::CollectBakeScene). Not the light sources: a lantern would stand in its own light.
        [[nodiscard]] const std::vector<PlacedModel>& GetPlacedModels() const noexcept;

        // The shadows of the grass for the baker (see BuildGrassShadowCasters): triangles in game meters, every three
        // corners one triangle.
        [[nodiscard]] const std::vector<glm::vec3>& GetGrassShadowCasters() const noexcept;

    private:
        // The entities of the level: those that draw the static geometry (one per texture) and the models standing in it.
        std::vector<entt::entity> m_entities;

        std::vector<CollisionBrush> m_collisionBrushes;
        std::vector<CollisionBrush> m_shotBrushes;
        std::vector<CollisionBrush> m_waterBrushes;
        std::vector<glm::vec3> m_openWater;
        BrushGrid m_collisionGrid;
        BrushGrid m_shotGrid;
        std::optional<Navigation::NavMesh> m_navMesh;

        // The navmesh being built in the background, with how long it took and the map it is for (for the log).
        struct NavMeshBuild
        {
            std::expected<Navigation::NavMesh, std::string> navMesh;
            double milliseconds = 0.0;
            std::string mapPath;
        };
        std::future<NavMeshBuild> m_navMeshBuild;

        // The models shots hit, and their tree being built (see BuildModelHitTree).
        struct ModelHitsBuild
        {
            std::optional<ModelHitTree> tree;
            double milliseconds = 0.0;
        };
        std::optional<ModelHitTree> m_modelHits;
        std::future<ModelHitsBuild> m_modelHitsBuild;

        PlayerStart m_playerStart;
        std::vector<MonsterStart> m_monsterStarts;
        std::vector<PickupStart> m_pickupStarts;
        LevelMeshStatistics m_statistics;
        Renderer::Sun m_sun;
        Renderer::Fog m_fog;
        std::optional<glm::dvec4> m_probeArea;
        std::vector<Renderer::ReflectionProbePlacement> m_reflectionProbes;

        // Where every face lies in the lightmap, for the baker.
        LightmapAtlas m_lightmap;
        std::vector<Core::ConvexPolygon> m_skyPolygons;
        std::vector<Renderer::PuddleMirror> m_puddles;
        std::vector<entt::entity> m_fireLights;
        std::vector<PlacedModel> m_placedModels;

        // The models shots hit: those of m_placedModels and of the light sources (torches, braziers, lanterns...).
        std::vector<ModelPlacement> m_shotModels;
        std::vector<glm::vec3> m_grassShadowCasters;
    };
}
