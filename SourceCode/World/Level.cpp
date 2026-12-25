#include "World/Level.h"

#include "Core/Logging/Log.h"
#include "Core/Scene/Name.h"
#include "Core/Scene/Transform.h"
#include "Core/Time/StepTimes.h"
#include "Renderer/Assets/MaterialFiles.h"
#include "Renderer/Fire.h"
#include "Renderer/Light.h"
#include "Renderer/MeshRenderer.h"
#include "Renderer/ModelRenderer.h"
#include "Renderer/Sky.h"
#include "Renderer/StainedGlass.h"
#include "Renderer/Water.h"
#include "World/LevelGrass.h"
#include "World/MeshSquares.h"
#include "World/LevelWater.h"
#include "World/LightSources.h"
#include "World/MapCoordinates.h"
#include "World/MapLights.h"
#include "World/MapReflectionProbes.h"
#include "World/NavMeshGeometry.h"

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <charconv>
#include <chrono>
#include <format>
#include <string_view>
#include <expected>
#include <future>
#include <iterator>
#include <optional>
#include <sstream>
#include <string>
#include <utility>

namespace Abomination::World
{
    using Core::LogCategory;
    using Core::LogLevel;

    namespace
    {
        // The size of the squares the meshes of the level are cut into (meters, see SplitMeshIntoSquares). Measured on the
        // route on the Intel laptop: 16 m made so many draws that the processor took 18 ms a frame to give them; 32 m and
        // 64 m freed the video card alike (31 FPS instead of 29), 64 m with half the draws of 32 m.
        constexpr float LevelSquareSize = 64.0f;

        // The texture of a face is a file in Assets/Textures, named in the map by its path there without the extension:
        // "Episode1/Wall_MossyBrick" -> "Textures/Episode1/Wall_MossyBrick.png".
        std::string MakeTexturePath(const std::string& textureName)
        {
            return "Textures/" + textureName + ".png";
        }

        const MapEntity* FindEntity(const MapData& map, const std::string& className)
        {
            for (const MapEntity& entity : map.entities)
                if (const std::string* entityClass = FindProperty(entity, "classname"); entityClass != nullptr)
                    if (*entityClass == className)
                        return &entity;

            return nullptr;
        }

        // The yaw of the "angle" property of a point entity (0 if it has none or it is not a number).
        float ReadEntityYaw(const MapEntity& entity)
        {
            double degrees = 0.0;
            if (const std::string* angle = FindProperty(entity, "angle"); angle != nullptr)
                std::from_chars(angle->data(), angle->data() + angle->size(), degrees);

            return ConvertMapAngleToYaw(degrees);
        }

        // Where a character with the box of the player appears: the center of its box and its yaw, from the origin and
        // the angle of its map entity.
        PlayerStart ReadCharacterStart(const MapEntity& entity)
        {
            PlayerStart start;
            if (const std::string* origin = FindProperty(entity, "origin"); origin != nullptr)
            {
                // The map stores the origin of the entity; the character is placed by the center of its box, which is a
                // little higher, and a hair above the floor (see PlayerStart.h). Z is up in the map, so the offset goes
                // along map Z.
                if (const std::optional<glm::dvec3> position = ParseVectorProperty(*origin); position.has_value())
                    start.boxCenter = ConvertMapPosition(
                        *position + glm::dvec3(0.0, 0.0, PlayerBoxCenterAboveOrigin + StartAboveFloor));
            }

            start.yaw = ReadEntityYaw(entity);

            return start;
        }

        PlayerStart ReadPlayerStart(const MapData& map)
        {
            const MapEntity* entity = FindEntity(map, "info_player_start");
            if (entity == nullptr)
            {
                Core::Log::Write(LogCategory::World, LogLevel::Warning, "The map has no info_player_start");

                return PlayerStart{};
            }

            // The player may start looking up (degrees, down below 0): the camera of the menu scene does.
            PlayerStart start = ReadCharacterStart(*entity);
            double pitchDegrees = 0.0;
            if (const std::string* pitch = FindProperty(*entity, "pitch"); pitch != nullptr)
                std::from_chars(pitch->data(), pitch->data() + pitch->size(), pitchDegrees);
            start.pitch = glm::radians(static_cast<float>(pitchDegrees));
            return start;
        }

        // A model standing in the level, in the Level lifetime group like the textures and meshes.
        entt::entity CreateModelEntity(entt::registry& registry, Renderer::RenderAssets& assets, const std::string& name,
                                       const std::string& modelPath, const Core::Transform& transform,
                                       Renderer::ShaderHandle shaderProgram)
        {
            const entt::entity entity = registry.create();
            registry.emplace<Core::Name>(entity, name);
            registry.emplace<Core::Transform>(entity, transform);
            registry.emplace<Renderer::ModelRenderer>(entity, Renderer::ModelRenderer{
                .model = assets.LoadModel(modelPath, Core::AssetLifetime::Level),
                .shaderProgram = shaderProgram,
            });

            return entity;
        }

        entt::entity CreateLightEntity(entt::registry& registry, const std::string& name, const MapLight& mapLight)
        {
            const entt::entity entity = registry.create();
            registry.emplace<Core::Name>(entity, name);
            registry.emplace<Core::Transform>(entity, mapLight.transform);
            registry.emplace<Renderer::Light>(entity, mapLight.light);

            return entity;
        }
    }

    Level Level::Create(entt::registry& registry, Renderer::RenderAssets& assets, const MapData& map,
                        const std::string& mapPath, const std::function<void(float)>& reportProgress)
    {
        Level level;

        // After every step, how much of the loading is done. The shares are the times of the steps in Chapel, the largest
        // level (673, 342, 114, 210, 198, 486 and 80 ms): the loading screen moves on as evenly as the time goes.
        const auto report = [&reportProgress](float fraction)
        {
            if (reportProgress)
                reportProgress(fraction);
        };
        level.m_playerStart = ReadPlayerStart(map);

        // How long every step of the loading takes, for the log: a level that loads slowly says where the time goes.
        using LoadClock = Core::Clock;
        Core::StepTimes loadSteps;
        // The textures load while the level mesh is built (it needs their sizes): their time is counted apart.
        std::chrono::duration<double, std::milli> textureTime{0.0};

        const std::optional<MapEntity> gatheredWorld = GatherWorld(map);
        if (!gatheredWorld.has_value())
        {
            Core::Log::Write(LogCategory::World, LogLevel::Error, "The map {} has no worldspawn entity", mapPath);

            return level;
        }
        const MapEntity* world = &*gatheredWorld;

        // Texture coordinates need the size of every texture, so the textures of the level are loaded here, into the Level
        // lifetime group like the meshes below: Unload() removes them all at once. A missing texture gets the
        // checkerboard fallback of the store (and a warning in the log), with the size of the fallback.
        const TextureSizeLookup getTextureSize = [&assets, &textureTime](const std::string& textureName)
        {
            const LoadClock::time_point start = LoadClock::now();
            const Renderer::TextureHandle handle =
                assets.textures.Load(MakeTexturePath(textureName), Core::AssetLifetime::Level);
            const Renderer::GLTexture& texture = assets.textures.Get(handle);
            textureTime += LoadClock::now() - start;
            return glm::ivec2(texture.GetWidth(), texture.GetHeight());
        };
        level.m_sun = ReadMapSun(*world);
        level.m_fog = ReadMapFog(*world);
        if (const std::string* area = FindProperty(*world, "_probe_area"))
        {
            std::istringstream stream(*area);
            glm::dvec4 corners;
            if (stream >> corners.x >> corners.y >> corners.z >> corners.w)
                level.m_probeArea = corners;
        }
        LevelMesh levelMesh = BuildLevelMesh(*world, getTextureSize, ReadMapFires(map));
        loadSteps.Finish("level mesh and lightmap layout");
        report(0.32f);
        loadSteps.AddNote(std::format("textures {:.0f} ms of it", textureTime.count()));
        level.m_statistics = levelMesh.statistics;

        // What characters bump into: the brushes of the world and the boxes of the light sources (torches, braziers),
        // which are clip: shots pass through them.
        MapEntity solidWorld = *world;
        for (const MapEntity& mapEntity : map.entities)
            if (const std::optional<MapLightSource> source = ReadMapLightSource(mapEntity); source.has_value())
                if (source->collisionBrush.has_value())
                    solidWorld.brushes.push_back(*source->collisionBrush);
        level.m_collisionBrushes = BuildCollisionBrushes(solidWorld, BrushSelection::All);
        level.m_shotBrushes = BuildCollisionBrushes(solidWorld, BrushSelection::WithoutClip);
        level.m_collisionGrid = BrushGrid(level.m_collisionBrushes);
        for (const MapEntity& mapEntity : map.entities)
            if (const std::string* className = FindProperty(mapEntity, "classname");
                className != nullptr && *className == WaterClassName)
                std::ranges::move(BuildCollisionBrushes(mapEntity, BrushSelection::All),
                                  std::back_inserter(level.m_waterBrushes));
        level.m_shotGrid = BrushGrid(level.m_shotBrushes);

        // The navmesh: where the dogs can walk and how they find their way (see Navigation::NavMesh). The dogs walk around
        // the light sources too. It is built on a thread of its own from a copy of the triangles (the lambda owns them),
        // so the game starts without waiting for it; CollectNavMesh takes it when it is done. Until then the dogs run
        // straight at the player (see Gameplay::UpdateMonsters).
        loadSteps.Finish("collision brushes");
        report(0.48f);
        auto buildNavMesh = [geometry = BuildNavMeshGeometry(solidWorld), mapPath]
        {
            const auto start = std::chrono::steady_clock::now();
            NavMeshBuild build{.navMesh = Navigation::NavMesh::Build(geometry, Navigation::NavMeshSettings{}),
                               .mapPath = mapPath};
            const std::chrono::duration<double, std::milli> time = std::chrono::steady_clock::now() - start;
            build.milliseconds = time.count();
            return build;
        };
        level.m_navMeshBuild = std::async(std::launch::async, std::move(buildNavMesh));

        // One entity per texture: every one is one draw call with its own material, found by the name of the texture (its
        // maps lie next to it, see Renderer::LoadMaterialByFileNames). The colors were loaded above, so their handles are
        // only returned now.
        loadSteps.Finish("navmesh geometry");
        report(0.535f);
        const Renderer::ShaderHandle shaderProgram = assets.shaders.Load("Shaders/Lit");
        // The squares of all the materials share one vertex buffer and one index buffer (see MeshStore::AddBatch), so the
        // renderer draws all that are in view in one call where it needs no material (the depth, the shadows). Gathered
        // first, added together after the loop.
        struct LevelSquare
        {
            std::string name;
            MeshSquare square;
            Renderer::Material material;
        };
        std::vector<LevelSquare> levelSquares;
        for (const LevelMeshPart& part : levelMesh.parts)
        {
            // The faces of sky brushes are the sky: no material, drawn by Renderer::DrawSky with the clouds of the sky.
            if (part.textureName == SkyTextureName)
            {
                const entt::entity sky = registry.create();
                registry.emplace<Core::Name>(sky, "Sky");
                registry.emplace<Core::Transform>(sky);
                registry.emplace<Renderer::SkySurface>(sky, Renderer::SkySurface{
                    .mesh = assets.meshes.Add(mapPath + "#" + part.textureName, part.data, Core::AssetLifetime::Level),
                });
                level.m_entities.push_back(sky);
                continue;
            }

            // Stained glass glows with the light behind it (see Renderer::StainedGlass.h).
            Renderer::Material material = Renderer::LoadMaterialByFileNames(assets.textures, MakeTexturePath(part.textureName),
                                                                            Core::AssetLifetime::Level);
            if (Renderer::IsStainedGlass(part.textureName))
                material.transmission = Renderer::GlassGlowClarity;

            // In squares (see SplitMeshIntoSquares), each drawn only when in view.
            std::vector<MeshSquare> squares = SplitMeshIntoSquares(part.data, LevelSquareSize);
            for (std::size_t index = 0; index < squares.size(); ++index)
                levelSquares.push_back({.name = std::format("{}#{}", part.textureName, index),
                                        .square = std::move(squares[index]),
                                        .material = material});
        }
        {
            std::vector<std::string> names;
            std::vector<const Renderer::MeshData*> parts;
            for (const LevelSquare& levelSquare : levelSquares)
            {
                names.push_back(std::format("{}#{}", mapPath, levelSquare.name));
                parts.push_back(&levelSquare.square.mesh);
            }
            const std::vector<Renderer::MeshHandle> meshes = assets.meshes.AddBatch(names, parts, Core::AssetLifetime::Level);
            for (std::size_t index = 0; index < levelSquares.size(); ++index)
            {
                const LevelSquare& levelSquare = levelSquares[index];
                const entt::entity entity = registry.create();
                registry.emplace<Core::Name>(entity, std::format("World geometry: {}", levelSquare.name));
                registry.emplace<Core::Transform>(entity);
                registry.emplace<Renderer::MeshRenderer>(entity, Renderer::MeshRenderer{
                    .mesh = meshes[index],
                    .material = levelSquare.material,
                    .shaderProgram = shaderProgram,
                    .boundsCenter = levelSquare.square.center,
                    .boundsRadius = levelSquare.square.radius,
                });
                level.m_entities.push_back(entity);
            }
        }

        loadSteps.Finish("meshes and materials");
        report(0.635f);

        // The water: one mesh of all its surfaces, its own shader, no lightmap (see Renderer::WaterRenderer).
        if (std::optional<WaterSurfaceData> water = BuildWaterSurface(map))
        {
            const Renderer::Material material = Renderer::LoadMaterialByFileNames(
                assets.textures, MakeTexturePath(water->textureName), Core::AssetLifetime::Level);
            const ShoreDistances shore = BuildShoreDistances(water->mesh, level.m_shotBrushes);
            level.m_openWater = FindOpenWater(water->mesh, shore);
            const entt::entity entity = registry.create();
            registry.emplace<Core::Name>(entity, "Water");
            registry.emplace<Renderer::WaterSurface>(entity, Renderer::WaterSurface{
                .mesh = assets.meshes.Add(mapPath + "#Water", water->mesh, Core::AssetLifetime::Level),
                .normals = material.normal,
                .color = material.baseColor,
                .height = water->mesh.vertices.front().position.y,
                .shoreDistances = Renderer::GLTexture::CreateByteGrid(shore.texels, shore.width, shore.height),
                .shoreCorner = shore.corner,
                .shoreSize = glm::vec2(shore.width, shore.height) * ShoreTexelSize,
                .cover = Renderer::GLTexture::CreateByteGrid(shore.cover, shore.width, shore.height),
            });
            level.m_entities.push_back(entity);
        }

        loadSteps.Finish("water");
        report(0.73f);

        // The grass: tufts scattered over the grassy ground (see BuildGrassMesh), one more mesh of the level lit by its
        // lightmap. The brushes that stop shots stand on the ground (walls, graves); clip does not, so grass grows
        // around the trunks of the trees.
        // The map names where the wide ground of the town grows grass: "_grass_areas" of the worldspawn, rectangles
        // "x0 y0 x1 y1" one after another (map units).
        GrassSettings grassSettings;
        if (const std::string* areas = FindProperty(*world, "_grass_areas"))
        {
            std::istringstream stream(*areas);
            glm::dvec4 area;
            while (stream >> area.x >> area.y >> area.z >> area.w)
                grassSettings.wideGroundAreas.push_back(area);
        }
        if (Renderer::MeshData grass = BuildGrassMesh(levelMesh.lightmap, level.m_shotBrushes, grassSettings);
            !grass.vertices.empty())
        {
            level.m_grassShadowCasters = BuildGrassShadowCasters(grass);
            const Renderer::Material material = Renderer::LoadMaterialByFileNames(
                assets.textures, MakeTexturePath(GrassTextureName), Core::AssetLifetime::Level);
            // In squares, each drawn only when in view and near (see SplitGrassIntoChunks).
            std::vector<GrassChunk> chunks = SplitGrassIntoChunks(grass, GrassChunkSize);
            for (std::size_t index = 0; index < chunks.size(); ++index)
            {
                const GrassChunk& chunk = chunks[index];
                const entt::entity entity = registry.create();
                registry.emplace<Core::Name>(entity, std::format("World geometry: grass {}", index));
                registry.emplace<Core::Transform>(entity);
                registry.emplace<Renderer::MeshRenderer>(entity, Renderer::MeshRenderer{
                    .mesh = assets.meshes.Add(std::format("{}#{}#{}", mapPath, GrassTextureName, index), chunk.mesh,
                                              Core::AssetLifetime::Level),
                    .material = material,
                    .shaderProgram = shaderProgram,
                    .windSway = GrassWindSway,
                    .boundsCenter = chunk.center,
                    .boundsRadius = chunk.radius,
                    .drawDistance = GrassDrawDistance,
                });
                level.m_entities.push_back(entity);
            }
        }

        loadSteps.Finish("grass");
        report(0.96f);

        // Models standing in the level (like the textures and meshes, they belong to the Level lifetime group), lights,
        // and the places of the monsters.
        int lightCount = 0;
        for (const MapEntity& mapEntity : map.entities)
        {
            const std::string* className = FindProperty(mapEntity, "classname");
            if (className == nullptr)
                continue;

            if (const std::optional<MapLight> mapLight = ReadMapLight(mapEntity); mapLight.has_value())
            {
                const bool isSpot = mapLight->light.type == Renderer::LightType::Spot;
                level.m_entities.push_back(CreateLightEntity(registry, isSpot ? "Spot light" : "Light", *mapLight));
                ++lightCount;
            }
            else if (const std::optional<MapLightSource> source = ReadMapLightSource(mapEntity); source.has_value())
            {
                // A torch, a brazier...: its model, and its light where its fire is, unless the fire is out.
                level.m_entities.push_back(
                    CreateModelEntity(registry, assets, source->name, source->modelPath, source->transform, shaderProgram));
                level.m_shotModels.push_back(ModelPlacement{.modelPath = source->modelPath, .transform = source->transform});
                if (source->light.has_value())
                {
                    const entt::entity light = CreateLightEntity(registry, source->name + " light", *source->light);
                    registry.emplace<Renderer::Flicker>(light, source->flicker);
                    level.m_entities.push_back(light);

                    // In the order of the entities of the map, as ReadMapFires lists them: its number in this list is
                    // its number among the fires of the faces.
                    level.m_fireLights.push_back(light);
                    ++lightCount;
                }
                for (const MapLightSource::PlacedFlame& placed : source->flames)
                {
                    const entt::entity flame = registry.create();
                    registry.emplace<Core::Name>(flame, source->name + " flame");
                    registry.emplace<Core::Transform>(flame, Core::Transform{.position = placed.position});
                    registry.emplace<Renderer::Flame>(flame, placed.flame);
                    level.m_entities.push_back(flame);
                }
            }
            else if (std::optional<Renderer::ReflectionProbePlacement> probe = ReadMapReflectionProbe(mapEntity))
            {
                level.m_reflectionProbes.push_back(*probe);
            }
            else if (*className == "smoke")
            {
                // Smoke with no flame (the embers of a fire burnt down): rate puffs per second, size meters wide, height
                // meters the puffs rise.
                const std::string* origin = FindProperty(mapEntity, "origin");
                const std::optional<glm::dvec3> position =
                    origin != nullptr ? ParseVectorProperty(*origin) : std::optional<glm::dvec3>();
                if (!position.has_value())
                    continue;
                const entt::entity smoke = registry.create();
                registry.emplace<Core::Name>(smoke, "Smoke");
                registry.emplace<Core::Transform>(smoke, Core::Transform{.position = ConvertMapPosition(*position)});
                registry.emplace<Renderer::SmokeSource>(smoke, Renderer::SmokeSource{
                    .puffsPerSecond = static_cast<float>(ReadNumberProperty(mapEntity, "rate", 1.5)),
                    .size = static_cast<float>(ReadNumberProperty(mapEntity, "size", 0.6)),
                    .height = static_cast<float>(ReadNumberProperty(mapEntity, "height", 0.8)),
                });
                level.m_entities.push_back(smoke);
            }
            else if (*className == "misc_model")
            {
                const std::string* modelPath = FindProperty(mapEntity, "model");
                if (modelPath == nullptr)
                {
                    Core::Log::Write(LogCategory::World, LogLevel::Warning, "A misc_model has no model property, skipped");
                    continue;
                }
                const Core::Transform transform = ReadMapModelTransform(mapEntity);
                const entt::entity model =
                    CreateModelEntity(registry, assets, "Model: " + *modelPath, *modelPath, transform, shaderProgram);
                Renderer::ModelRenderer& modelRenderer = registry.get<Renderer::ModelRenderer>(model);
                modelRenderer.hasBakedShadow = true;
                // "drawdistance": meters from the eyes it is still drawn within (0, the default: always).
                modelRenderer.drawDistance = static_cast<float>(ReadNumberProperty(mapEntity, "drawdistance", 0.0));
                // "windsway": how far the wind sways its top (meters; 0, the default: it stands still), a bush.
                modelRenderer.windSway = static_cast<float>(ReadNumberProperty(mapEntity, "windsway", 0.0));
                level.m_entities.push_back(model);
                level.m_placedModels.push_back(PlacedModel{.modelPath = *modelPath, .transform = transform});
                level.m_shotModels.push_back(ModelPlacement{.modelPath = *modelPath, .transform = transform});
            }
            else if (className->starts_with("monster_"))
            {
                // Only the place is kept: monsters are gameplay entities, created by the Gameplay module.
                MonsterStart start{.className = *className, .yaw = ReadEntityYaw(mapEntity)};
                if (const std::string* origin = FindProperty(mapEntity, "origin"); origin != nullptr)
                    if (const std::optional<glm::dvec3> position = ParseVectorProperty(*origin); position.has_value())
                        start.origin = ConvertMapPosition(*position);
                level.m_monsterStarts.push_back(std::move(start));
            }
            else if (className->starts_with("pickup_"))
            {
                // Only the place, like a monster.
                PickupStart start{.className = *className, .yaw = ReadEntityYaw(mapEntity)};
                if (const std::string* origin = FindProperty(mapEntity, "origin"); origin != nullptr)
                    if (const std::optional<glm::dvec3> position = ParseVectorProperty(*origin); position.has_value())
                        start.origin = ConvertMapPosition(*position);
                level.m_pickupStarts.push_back(std::move(start));
            }
        }

        loadSteps.Finish("models, lights and monsters");
        report(1.0f);

        // The triangles of the models for shots, read and sorted on a thread of their own (see BuildModelHitTree).
        level.m_modelHitsBuild = std::async(std::launch::async,
                                            [placements = level.m_shotModels, directory = assets.models.GetAssetsDirectory()]
                                            {
                                                const auto start = std::chrono::steady_clock::now();
                                                ModelHitsBuild build{.tree = BuildModelHitTree(placements, directory)};
                                                const std::chrono::duration<double, std::milli> time =
                                                    std::chrono::steady_clock::now() - start;
                                                build.milliseconds = time.count();
                                                return build;
                                            });
        Core::Log::Write(LogCategory::World, LogLevel::Info, "Level {} load steps: {}", mapPath, loadSteps.GetText());
        Core::Log::Write(LogCategory::World, LogLevel::Info,
                         "Level {} loaded: {} brushes, {} faces, {} triangles, {} textures, {} collision brushes, {} lights",
                         mapPath, level.m_statistics.brushCount, level.m_statistics.faceCount,
                         level.m_statistics.triangleCount, levelMesh.parts.size(), level.m_collisionBrushes.size(),
                         lightCount);

        // A level too large for the lightmap at the usual luxel size is lit more coarsely: worth knowing.
        if (level.m_statistics.lightmapLuxelSize > LightmapLuxelSize)
            Core::Log::Write(LogCategory::World, LogLevel::Warning,
                             "The faces of {} do not fit in the lightmap at {} units per luxel: laid out at {}", mapPath,
                             LightmapLuxelSize, level.m_statistics.lightmapLuxelSize);
        Core::Log::Write(LogCategory::World, LogLevel::Info, "Lightmap of {}: {} faces, {:.0f}% of the atlas", mapPath,
                         levelMesh.lightmap.faces.size(), level.m_statistics.lightmapFill * 100.0);
        level.m_lightmap = std::move(levelMesh.lightmap);
        level.m_skyPolygons = std::move(levelMesh.skyPolygons);
        level.m_puddles = std::move(levelMesh.puddles);

        return level;
    }

    void Level::Unload(entt::registry& registry, Renderer::RenderAssets& assets)
    {
        // The entities first: their components hold handles to the assets removed below. A removed handle would only
        // draw the fallback, but nothing should be left referring to a level that is gone.
        for (const entt::entity entity : m_entities)
            if (registry.valid(entity))
                registry.destroy(entity);

        assets.RemoveAll(Core::AssetLifetime::Level);
        *this = Level{};

        Core::Log::Write(LogCategory::World, LogLevel::Info, "Level unloaded");
    }

    const PlayerStart& Level::GetPlayerStart() const noexcept
    {
        return m_playerStart;
    }

    const std::vector<MonsterStart>& Level::GetMonsterStarts() const noexcept
    {
        return m_monsterStarts;
    }

    const std::vector<PickupStart>& Level::GetPickupStarts() const noexcept
    {
        return m_pickupStarts;
    }

    const LevelMeshStatistics& Level::GetStatistics() const noexcept
    {
        return m_statistics;
    }

    BrushSet Level::GetCollisionBrushes() const noexcept
    {
        return {m_collisionBrushes, &m_collisionGrid};
    }

    BrushSet Level::GetShotBrushes() const noexcept
    {
        return {m_shotBrushes, &m_shotGrid};
    }

    BrushSet Level::GetWaterBrushes() const noexcept
    {
        return {m_waterBrushes};
    }

    const Navigation::NavMesh* Level::GetNavMesh() const noexcept
    {
        return m_navMesh.has_value() ? &*m_navMesh : nullptr;
    }

    void Level::CollectNavMesh()
    {
        // A future that was never started or was already taken is not valid; one still working is not ready.
        if (!m_navMeshBuild.valid() || m_navMeshBuild.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return;

        NavMeshBuild build = m_navMeshBuild.get();
        if (build.navMesh.has_value())
        {
            Core::Log::Write(LogCategory::World, LogLevel::Info, "Navmesh built in the background in {:.1f} ms: {} polygons",
                             build.milliseconds, build.navMesh->GetPolygons().size());
            m_navMesh = std::move(*build.navMesh);
        }
        else
        {
            Core::Log::Write(LogCategory::World, LogLevel::Warning, "No navmesh for {}: {}", build.mapPath,
                             build.navMesh.error());
        }
    }

    ShotTargets Level::GetShotTargets() const noexcept
    {
        return {.walls = GetShotBrushes(), .water = GetWaterBrushes(), .models = m_modelHits ? &*m_modelHits : nullptr};
    }

    void Level::CollectModelHits()
    {
        if (!m_modelHitsBuild.valid() || m_modelHitsBuild.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return;
        ModelHitsBuild build = m_modelHitsBuild.get();
        m_modelHits = std::move(build.tree);
        Core::Log::Write(LogCategory::World, LogLevel::Info,
                         "Models shots hit: {} triangles, built in the background in {:.1f} ms",
                         m_modelHits ? m_modelHits->triangles.GetTriangles().size() : 0, build.milliseconds);
    }

    void Level::FinishModelHits()
    {
        if (m_modelHitsBuild.valid())
            m_modelHitsBuild.wait();
        CollectModelHits();
    }

    void Level::FinishNavMesh()
    {
        if (m_navMeshBuild.valid())
            m_navMeshBuild.wait();
        CollectNavMesh();
    }

    const Renderer::Sun& Level::GetSun() const noexcept
    {
        return m_sun;
    }

    Renderer::Sun& Level::GetSun() noexcept
    {
        return m_sun;
    }

    const Renderer::Fog& Level::GetFog() const noexcept
    {
        return m_fog;
    }

    const std::optional<glm::dvec4>& Level::GetProbeArea() const noexcept
    {
        return m_probeArea;
    }

    const std::vector<Renderer::ReflectionProbePlacement>& Level::GetReflectionProbes() const noexcept
    {
        return m_reflectionProbes;
    }

    const LightmapAtlas& Level::GetLightmapAtlas() const noexcept
    {
        return m_lightmap;
    }

    const std::vector<Core::ConvexPolygon>& Level::GetSkyPolygons() const noexcept
    {
        return m_skyPolygons;
    }

    const std::vector<entt::entity>& Level::GetFireLights() const noexcept
    {
        return m_fireLights;
    }

    void Level::SetPlayerStart(const PlayerStart& start) noexcept
    {
        m_playerStart = start;
    }

    const std::vector<Level::PlacedModel>& Level::GetPlacedModels() const noexcept
    {
        return m_placedModels;
    }

    const std::vector<glm::vec3>& Level::GetGrassShadowCasters() const noexcept
    {
        return m_grassShadowCasters;
    }
}
