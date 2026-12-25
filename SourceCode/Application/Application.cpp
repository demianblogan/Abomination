#include "Application/Application.h"

#include "Baking/LightmapFile.h"
#include "Core/BuildConfiguration.h"
#include "Core/Files/FileSystem.h"
#include "Core/Files/SettingsFile.h"
#include "Core/Files/Image.h"
#include "Core/Logging/Log.h"
#include "Core/Math/Units.h"
#include "Core/Profiling/ProfileZone.h"
#include "Core/Scene/Transform.h"
#include "Core/Scene/TransformInterpolation.h"
#include "Core/Time/FrameStatistics.h"
#include "Core/Time/FrameTimer.h"
#include "Core/Time/StepTimes.h"
#include "Gameplay/Animation/Animator.h"
#include "Gameplay/Camera/FreeFlyCameraSystem.h"
#include "Gameplay/Camera/ViewSystem.h"
#include "Gameplay/Effects/Fires.h"
#include "Gameplay/Enemies/MonsterDebug.h"
#include "Gameplay/Camera/MouseLook.h"
#include "Gameplay/Enemies/LimpBody.h"
#include "Gameplay/Enemies/Monsters.h"
#include "Physics/CharacterBody.h"
#include "Gameplay/GameplaySettingsFiles.h"
#include "Gameplay/Pickups/Pickups.h"
#include "Gameplay/Player/DamageReaction.h"
#include "Gameplay/Player/Player.h"
#include "Gameplay/Player/PlayerSystem.h"
#include "Gameplay/Spin.h"
#include "Gameplay/Weapons/MuzzleLight.h"
#include "Gameplay/Weapons/Shells.h"
#include "Gameplay/Weapons/Weapon.h"
#include "Gameplay/Weapons/WeaponSwitch.h"
#include "Gameplay/Weapons/WeaponSystem.h"
#include "Gameplay/Weapons/WeaponViewModel.h"
#include "Gameplay/Weapons/WeaponWheel.h"
#include "Input/InputNames.h"
#include "Platform/SystemServices.h"
#include "Renderer/Camera/CameraLens.h"
#include "Renderer/Camera/Frustum.h"
#include "Renderer/Camera/View.h"
#include "Renderer/Assets/GLTFLoader.h"
#include "Renderer/ColorSpace.h"
#include "Renderer/Debug/LightDebugLines.h"
#include "Renderer/FogVolume.h"
#include "Renderer/Fire.h"
#include "Renderer/Light.h"
#include "Renderer/ModelOutline.h"
#include "Renderer/OpenGL/DebugOutput.h"
#include "Renderer/OpenGL/GLDebugGroup.h"
#include "Renderer/OpenGL/GPUProfileZone.h"
#include "Renderer/OpenGL/GPUProfiling.h"
#include "Renderer/OpenGL/OpenGLLoader.h"
#include "Renderer/OpenGL/RenderCommands.h"
#include "Renderer/OpenGL/ShaderInterface.h"
#include "Renderer/PuddleMirror.h"
#include "Renderer/RenderSettingsFile.h"
#include "Renderer/RenderSystem.h"
#include "Renderer/Sky.h"
#include "Renderer/StainedGlass.h"
#include "Renderer/SunShafts.h"
#include "UI/AudioOptionRows.h"
#include "UI/ControlOptionRows.h"
#include "UI/GraphicsOptionRows.h"
#include "UI/HUD.h"
#include "World/CollisionTrace.h"
#include "World/Episode.h"
#include "World/Level.h"
#include "World/MapCoordinates.h"
#include "World/MapParser.h"

#include <glm/exponential.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <format>
#include <fstream>
#include <future>
#include <system_error>
#include <thread>
#include <unordered_map>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace Abomination
{
    using Core::LogCategory;
    using Core::LogLevel;

    namespace
    {
        // Where --start and the scenes of the pictures put the player, as an info_player_start of the map would.
        World::PlayerStart MakePlayerStart(const std::array<double, 5>& place)
        {
            const auto [x, y, z, angle, pitch] = place;
            return {
                .boxCenter = World::ConvertMapPosition({x, y, z + World::PlayerBoxCenterAboveOrigin + World::StartAboveFloor}),
                .yaw = World::ConvertMapAngleToYaw(angle),
                .pitch = glm::radians(static_cast<float>(pitch)),
            };
        }

        // A neutral dark gray, so the colors of the scene are easy to judge.
        constexpr glm::vec4 BackgroundColor{0.12f, 0.12f, 0.13f, 1.0f};

        // The map loaded at start, relative to the assets folder. Its meshes are named after it in the mesh store
        // ("Maps/Chapel.map#Episode1/Wall_MossyBlocks"). Test.map, the first test room, stays for experiments.
        const std::string StartMapPath = "Maps/Chapel.map";

        // The scene behind the main menu: a copy of the start map with only what its still camera sees (made by
        // Tools/MenuScene), lit by a lightmap of its own and graded like the start map.
        const std::string MenuMapPath = "Maps/MainMenu.map";

        // The theme of the main menu, relative to the assets folder, and how long it rises from silence and fades out: the
        // fade out a little longer than the screen going black (ScreenFadeOutDuration), so it ends in the black.
        const std::string MenuMusicPath = "Music/MainMenuTheme.mp3";
        constexpr float MenuMusicFadeInSeconds = 1.0f;
        constexpr float MenuMusicFadeOutSeconds = 1.0f;

        // The wind in the grass under the sounds of the place behind the main menu (a loop of almost five minutes, read
        // from the disk like the theme), rising and fading with it.
        const std::string MenuWindPath = "Sounds/Ambient/WindLoop.ogg";

        // The same wind in the level, quieter: there it is under the steps, the shots and the dogs.
        constexpr float LevelWindVolume = 0.6f;
        constexpr float LevelWindFadeInSeconds = 2.0f;

        // The pitch of going back against a press, and of a value to the left against one to the right: the same sound,
        // lower, so the two ways are told apart by ear. A pitch of 0.8 is a little less than a major third lower.
        constexpr float MenuBackPitch = 0.8f;
        constexpr float MenuDecreasePitch = 0.85f;

        // A fast mouse runs over the items quicker than their sound lasts. A voice cut off in the middle of its wave clicks:
        // so the sound before is faded out under the next one instead, and the sounds of such a run come no closer than
        // this (the ones between are dropped; the ear hears a run of ticks either way).
        constexpr auto MenuQuickSoundSpacing = std::chrono::milliseconds(40);
        constexpr float MenuQuickSoundFadeSeconds = 0.05f;

        // The map loaded when the game starts: the scene of the menu, or a level straight away (--map, or the start map for
        // a run that skips the menu).
        std::string ChooseFirstMapPath(const LaunchOptions& options)
        {
            if (!options.mapPath.empty())
                return options.mapPath;
            return StartsInLevel(options) ? StartMapPath : MenuMapPath;
        }

        // How long a frame lasts while the lightmap bakes (see Run): four frames a second are enough for a progress bar
        // and a Cancel button, and leave the computer to the baker.
        constexpr std::chrono::milliseconds BakeScreenFrameTime{250};

        // The descriptions of the episodes (see World::Episode), relative to the assets: the Levels menu and the color
        // grade of a level come from them.
        const std::string EpisodesFolder = "Episodes";

        // The settings saved from the windows of the debug overlay, relative to the assets: the Graphics windows (see
        // Renderer::BindRenderSettings), the Player, Enemies and World windows (see Gameplay::BindPlayerSettings, ...).
        const std::string GraphicsSettingsPath = "Settings/Graphics.settings";

        // The options of the player, in their own folder (see Platform::GetUserDataDirectory), with a line at the top.
        constexpr std::string_view GameOptionsFileName = "Options.settings";
        constexpr std::string_view GameOptionsComment =
            "# The options of the game, as chosen in its menu; names left out keep the defaults.\r\n";
        const std::string PlayerSettingsPath = "Settings/Player.settings";
        const std::string EnemySettingsPath = "Settings/Enemies.settings";
        const std::string WorldSettingsPath = "Settings/World.settings";

        // The volume of every sound tuned by ear in the Audio window (see Audio::SoundTuning), and the comment a new file
        // of it starts with.
        const std::string SoundTuningPath = "Settings/Sounds.settings";
        constexpr std::string_view SoundTuningComment =
            "# The volume of every sound, tuned by ear in the Audio window of the debug overlay (F1): it multiplies the\r\n"
            "# volume the code gives the sound, before its group and the master. See Audio::SoundTuning.\r\n";

        // The comment a settings file gets when it is saved for the first time; later saves keep the one in the file.
        constexpr std::string_view SettingsFileComment =
            "# Saved from the debug overlay (F1); names left out keep the defaults of the code. See Core::SettingsFile.\r\n";

        // The width of debug lines in pixels at 100% display scale.
        constexpr float DebugLineWidth = 2.5f;

        // How much brighter the light of the probes is on the weapon in the hands (see Renderer::SceneLighting::ambientScale):
        // under a grey sky its side away from the sun was a dark blur, the grey barrel and the brown wood one color.
        constexpr float WeaponAmbientScale = 1.6f;

        // Under what the weapon and the hands are tracked in Application::m_weaponMotion (any two different keys).
        constexpr entt::entity WeaponMotionKey{0};
        constexpr entt::entity HandsMotionKey{1};

        // How often a Debug build looks for changed shader files (seconds); a saved shader is used 0.5-1 s later.
        constexpr float ShaderCheckInterval = 0.5f;

        // The brushes of the level sorted into cubes of ChunkSize meters over the grid of the probes, each cube with the
        // brushes that reach into it or within a probe spacing beyond it. A line from a probe to its neighbour stays in the
        // box from the smaller of their corners one spacing on, so it is tested against the brushes of the cube of that
        // corner only: a few dozen instead of all of them (half a million lines took 19 s against all).
        //
        // A cube keeps, for each of its brushes, the box around it in floats and the number of the brush: 28 bytes, so the
        // boxes of a cube of the town (up to 3300 brushes) fit into the cache of the processor, and a line looks at the
        // planes of a brush (some 150 bytes away in memory) only when it passes through its box. All cubes in one list,
        // each from its start in chunkStarts to the next (as BrushGrid keeps its cells): a few allocations, not thousands.
        struct BrushChunks
        {
            static constexpr float ChunkSize = 4.0f;

            struct Entry
            {
                glm::vec3 minimum{0.0f};
                glm::vec3 maximum{0.0f};
                std::uint32_t brush = 0;
            };

            std::span<const World::CollisionBrush> brushes;
            glm::vec3 origin{0.0f};
            glm::ivec3 count{0};
            std::vector<std::uint32_t> chunkStarts;
            std::vector<Entry> entries;

            // The cube a point (meters) is in, clamped to the grid.
            [[nodiscard]] glm::ivec3 FindChunk(const glm::vec3& position) const
            {
                return glm::clamp(glm::ivec3(glm::floor((position - origin) / ChunkSize)), glm::ivec3(0), count - 1);
            }

            [[nodiscard]] std::size_t GetChunkIndex(const glm::ivec3& chunk) const
            {
                return (static_cast<std::size_t>(chunk.z) * count.y + chunk.y) * count.x + chunk.x;
            }

            // Whether a line from one probe to its neighbour hits a brush: it stops at the first one found. With passesSky
            // the brushes with a face of the sky do not count.
            [[nodiscard]] bool IsLineBlocked(const glm::vec3& from, const glm::vec3& to, bool passesSky = false) const
            {
                const std::size_t chunk = GetChunkIndex(FindChunk(glm::min(from, to)));
                const glm::vec3 lineMinimum = glm::min(from, to) - BoxMargin;
                const glm::vec3 lineMaximum = glm::max(from, to) + BoxMargin;
                for (std::uint32_t index = chunkStarts[chunk]; index < chunkStarts[chunk + 1]; ++index)
                {
                    // The box around the line first (a line between neighbours is at most a spacing long, so its box is
                    // small and misses most boxes), then the brush itself.
                    const Entry& entry = entries[index];
                    if (glm::any(glm::lessThan(lineMaximum, entry.minimum)) ||
                        glm::any(glm::greaterThan(lineMinimum, entry.maximum)))
                        continue;
                    if (passesSky && !brushes[entry.brush].isSkyFace.empty())
                        continue;
                    const World::TraceResult trace = World::TraceBox(
                        World::CollisionWorld(brushes.subspan(entry.brush, 1)), from, to, glm::dvec3(0.0));
                    if (trace.startsInSolid || trace.fraction < 1.0)
                        return true;
                }
                return false;
            }

            // Whether a roof is between a probe and the one above it: as IsLineBlocked, but through the brushes of the sky,
            // which close the level at its top.
            [[nodiscard]] bool IsRoofBetween(const glm::vec3& from, const glm::vec3& to) const
            {
                return IsLineBlocked(from, to, true);
            }

            // The boxes are a little larger than the brushes, so a line that only grazes a face (where TraceBox, with its
            // own small margin, still counts a hit) is not missed because the box was rounded to floats.
            static constexpr float BoxMargin = 0.01f;
        };

        BrushChunks SortBrushesIntoChunks(std::span<const World::CollisionBrush> brushes,
                                          const Baking::LightProbeGrid& grid)
        {
            BrushChunks chunks;
            chunks.brushes = brushes;
            chunks.origin = grid.origin;
            chunks.count = glm::max(glm::ivec3(glm::ceil(glm::vec3(grid.size) * grid.spacing / BrushChunks::ChunkSize)),
                                    glm::ivec3(1));
            const std::size_t chunkCount = static_cast<std::size_t>(chunks.count.x) * chunks.count.y * chunks.count.z;

            // Every cube the bounds of a brush, grown by a spacing towards the smaller side, reach.
            const auto forEachChunk = [&](const World::CollisionBrush& brush, const auto& action)
            {
                const glm::ivec3 first = chunks.FindChunk(glm::vec3(brush.bounds.minimum) - grid.spacing);
                const glm::ivec3 last = chunks.FindChunk(glm::vec3(brush.bounds.maximum));
                for (int z = first.z; z <= last.z; ++z)
                    for (int y = first.y; y <= last.y; ++y)
                        for (int x = first.x; x <= last.x; ++x)
                            action(chunks.GetChunkIndex({x, y, z}));
            };

            // Two passes: count the brushes of every cube, then put them in, each cube at its start.
            std::vector<std::uint32_t> counts(chunkCount, 0);
            for (const World::CollisionBrush& brush : brushes)
                forEachChunk(brush, [&counts](std::size_t chunk) { ++counts[chunk]; });
            chunks.chunkStarts.resize(chunkCount + 1, 0);
            for (std::size_t chunk = 0; chunk < chunkCount; ++chunk)
                chunks.chunkStarts[chunk + 1] = chunks.chunkStarts[chunk] + counts[chunk];
            chunks.entries.resize(chunks.chunkStarts.back());
            std::vector<std::uint32_t> filled(chunks.chunkStarts.begin(), chunks.chunkStarts.end() - 1);
            for (std::uint32_t index = 0; index < brushes.size(); ++index)
            {
                const World::CollisionBrush& brush = brushes[index];
                const BrushChunks::Entry entry{
                    .minimum = glm::vec3(brush.bounds.minimum) - BrushChunks::BoxMargin,
                    .maximum = glm::vec3(brush.bounds.maximum) + BrushChunks::BoxMargin,
                    .brush = index,
                };
                forEachChunk(brush, [&](std::size_t chunk) { chunks.entries[filled[chunk]++] = entry; });
            }
            return chunks;
        }

        // How brightly fog is lit at every probe of grid compared with the open air (openAir, see
        // Baking::CalculateOpenAirFogLight), kept from shining through the walls and smoothed.
        // With it how much of the sun every probe sees under the open sky (see Baking::CalculateOpenSun).
        struct FogLights
        {
            std::vector<glm::vec3> lights;
            std::vector<float> openSun;
        };

        FogLights CalculateFogLights(const Baking::LightProbeGrid& grid, const glm::vec3& openAir,
                                     std::span<const World::CollisionBrush> brushes)
        {
            std::vector<glm::vec3> fogLights;
            fogLights.reserve(grid.probes.size());
            for (const Baking::LightProbe& probe : grid.probes)
                fogLights.push_back(Baking::CalculateProbeFogLight(probe, glm::vec3(0.0f)) / openAir);
            // No light of the courtyard through the walls (see SealProbeValuesAcrossWalls): a wall is where a line from probe
            // to probe hits a brush of the level, tested against the brushes of its cube only.
            // Then smoothed over the neighbouring probes: no boxes of haze where the sun comes in (see BlurProbeValues). In
            // this order: the blur would carry the light through the walls again.
            const BrushChunks chunks = SortBrushesIntoChunks(brushes, grid);
            Baking::SealProbeValuesAcrossWalls(fogLights, grid, [&chunks](const glm::vec3& from, const glm::vec3& to)
            {
                return chunks.IsLineBlocked(from, to);
            });
            Baking::BlurProbeValues(fogLights, grid.size);
            std::vector<float> openSun = Baking::CalculateOpenSun(grid, [&chunks](const glm::vec3& from, const glm::vec3& to)
            {
                return chunks.IsRoofBetween(from, to);
            });
            return {.lights = std::move(fogLights), .openSun = std::move(openSun)};
        }

        // The probes of a level in video memory (see Renderer::LightProbeVolume): the fine grid and after it along z the
        // coarse one (if any), their numbers split into the five textures, and how brightly fog is lit at every probe
        // compared with the open air under sun (see Baking::CalculateOpenAirFogLight, measured on the fine grid, where the
        // fights are); nothing for an empty grid.
        std::optional<Renderer::LightProbeVolume> CreateLightProbeVolume(const Baking::LightProbeGrid& fine,
                                                                         const Baking::LightProbeGrid& coarse,
                                                                         const Renderer::Sun& sun,
                                                                         std::span<const World::CollisionBrush> brushes)
        {
            if (fine.probes.empty())
                return std::nullopt;
            const glm::vec3 sunLight = sun.color * sun.intensity;
            const glm::vec3 openAir = glm::max(Baking::CalculateOpenAirFogLight(fine, sunLight), glm::vec3(1e-4f));

            // The size of the textures: as wide and high as the larger grid, as deep as both.
            const bool hasCoarse = !coarse.probes.empty();
            const glm::ivec3 coarseSize = hasCoarse ? coarse.size : glm::ivec3(0);
            const glm::ivec3 size(std::max(fine.size.x, coarseSize.x), std::max(fine.size.y, coarseSize.y),
                                  fine.size.z + coarseSize.z);
            const std::size_t texelCount =
                static_cast<std::size_t>(size.x) * static_cast<std::size_t>(size.y) * static_cast<std::size_t>(size.z);
            std::vector<float> red(texelCount * 4, 0.0f), green(texelCount * 4, 0.0f), blue(texelCount * 4, 0.0f);
            std::vector<float> sunSeen(texelCount, 0.0f), fog(texelCount * 4, 0.0f);

            // Copies grid into the textures from the layer firstZ on.
            const auto copy = [&](const Baking::LightProbeGrid& grid, int firstZ)
            {
                const FogLights fogLights = CalculateFogLights(grid, openAir, brushes);
                std::size_t index = 0;
                for (int z = 0; z < grid.size.z; ++z)
                    for (int y = 0; y < grid.size.y; ++y)
                        for (int x = 0; x < grid.size.x; ++x, ++index)
                        {
                            const Baking::LightProbe& probe = grid.probes[index];
                            const std::size_t texel = (static_cast<std::size_t>(firstZ + z) * size.y + y) * size.x + x;
                            std::copy_n(&probe.red.x, 4, &red[texel * 4]);
                            std::copy_n(&probe.green.x, 4, &green[texel * 4]);
                            std::copy_n(&probe.blue.x, 4, &blue[texel * 4]);
                            sunSeen[texel] = probe.sunVisibility;
                            const glm::vec3& fogLight = fogLights.lights[index];
                            fog[texel * 4] = fogLight.r;
                            fog[texel * 4 + 1] = fogLight.g;
                            fog[texel * 4 + 2] = fogLight.b;
                            fog[texel * 4 + 3] = fogLights.openSun[index];
                        }
            };
            copy(fine, 0);
            if (hasCoarse)
                copy(coarse, fine.size.z);

            const auto create = [&size](const std::vector<float>& values, int channelCount)
            {
                return Renderer::GLTexture::CreateVolume(values, size.x, size.y, size.z, channelCount);
            };
            return Renderer::LightProbeVolume{
                .red = create(red, 4),
                .green = create(green, 4),
                .blue = create(blue, 4),
                .sun = create(sunSeen, 1),
                .fog = create(fog, 4),
                .corner = fine.origin - glm::vec3(fine.spacing * 0.5f),
                .scale = glm::vec3(1.0f / fine.spacing),
                .fineSize = glm::vec3(fine.size),
                .coarseCorner = hasCoarse ? coarse.origin - glm::vec3(coarse.spacing * 0.5f) : glm::vec3(0.0f),
                .coarseScale = hasCoarse ? glm::vec3(1.0f / coarse.spacing) : glm::vec3(0.0f),
                .coarseSize = glm::vec3(coarseSize),
                // The sun part of the fog light of a probe in full sun (see Baking::CalculateProbeFogLight).
                .fogSunLight = Baking::CalculateProbeFogLight(Baking::LightProbe{.sunVisibility = 1.0f}, sunLight) / openAir,
            };
        }

        // What the bake needs to know of a texture: how much of the light it reflects, and how much of the picture is cut
        // out (see CalculateTextureLight).
        struct TextureLight
        {
            glm::vec3 albedo{0.5f};
            float openPart = 0.0f;
        };

        // How much of the light a texture reflects (for the bounce of the baked light): the average of its pixels in linear
        // values, so a dark joint between bright stones counts as little light, as it does. Fully transparent pixels (the
        // holes of a grille) reflect nothing and are left out. Kept below 0.9: nothing real reflects all the light, and a
        // bright surface reflecting almost all would make the bounce too strong. Half gray if the image cannot be read.
        // And the part of its pixels that are transparent (the game cuts them out, see Renderer::GLTexture::CutOutAlpha):
        // light passes there.
        TextureLight CalculateTextureLight(const std::filesystem::path& path)
        {
            const std::expected<Core::Image, std::string> image = Core::LoadImageFile(path);
            if (!image.has_value())
                return {};

            glm::dvec3 sum(0.0);
            std::size_t count = 0, total = 0;
            for (std::size_t index = 0; index + 3 < image->pixels.size(); index += Core::ImageChannelCount)
            {
                ++total;
                if (image->pixels[index + 3] < 128)
                    continue;
                const glm::vec3 color(image->pixels[index], image->pixels[index + 1], image->pixels[index + 2]);
                sum += glm::dvec3(Renderer::ConvertSRGBToLinear(color / 255.0f));
                ++count;
            }
            const float openPart = total == 0 ? 0.0f : 1.0f - static_cast<float>(count) / static_cast<float>(total);
            if (count == 0)
                return {.albedo = glm::vec3(0.5f), .openPart = openPart};
            return {.albedo = glm::min(glm::vec3(sum / static_cast<double>(count)), glm::vec3(0.9f)), .openPart = openPart};
        }

        // The light one face of a pane of stained glass lets through (see Renderer::StainedGlass.h), from the average color
        // of its texture (albedo, linear): the hue of the picture made as bright as GlassClarity in its brightest color,
        // then its square root, as a ray crosses the two faces of the pane.
        glm::vec3 CalculateGlassTransmittance(const glm::vec3& albedo)
        {
            const float brightest = std::max({albedo.r, albedo.g, albedo.b, 0.001f});
            return glm::sqrt(albedo * (Renderer::GlassClarity / brightest));
        }
    }

    std::expected<Application, std::string> Application::Create(const std::filesystem::path& assetsDirectory,
                                                                Core::LogHistory& logHistory,
                                                                const LaunchOptions& options)
    {
        // How long every step of the start takes, for the log (the constructor and the level write their own steps).
        Core::StepTimes startSteps;

        // The map is read in a thread of its own while SDL, the window and OpenGL start: it needs none of them, and it is
        // the longest step here (30 MB of text, about a second). Its entities are created in the constructor, where the
        // registry exists. The sound card starts in another thread for the same reason (half a second to open it).
        std::future<std::expected<World::MapData, std::string>> mapLoading =
            std::async(std::launch::async,
                       [path = assetsDirectory / ChooseFirstMapPath(options)] { return World::LoadMapFile(path); });
        std::future<Audio::AudioEngine> audioStarting =
            std::async(std::launch::async, [&assetsDirectory] { return Audio::AudioEngine(assetsDirectory); });

        std::expected<Platform::SDLLibrary, std::string> SDLLibrary = Platform::SDLLibrary::Initialize();
        if (!SDLLibrary.has_value())
            return std::unexpected(SDLLibrary.error());
        startSteps.Finish("SDL");

        std::expected<Platform::Window, std::string> window = Platform::Window::Create(Platform::WindowSettings{});
        if (!window.has_value())
            return std::unexpected(window.error());

        // The window has created the OpenGL context, so the OpenGL functions can be loaded now.
        std::expected<void, std::string> loadingResult = Renderer::LoadOpenGLFunctions();
        if (!loadingResult.has_value())
            return std::unexpected(loadingResult.error());

        if constexpr (Core::IsDebugBuild)
            Renderer::EnableDebugOutput();

        Renderer::StartGPUProfiling();
        startSteps.Finish("window and OpenGL");

        std::expected<Renderer::ShaderStore, std::string> shaders = Renderer::ShaderStore::Create(assetsDirectory);
        if (!shaders.has_value())
            return std::unexpected(shaders.error());
        startSteps.Finish("shaders");

        Renderer::RenderAssets renderAssets{
            .textures = Renderer::TextureStore(assetsDirectory),
            .shaders = std::move(*shaders),
            .meshes = Renderer::MeshStore(),
            .models = Renderer::ModelStore(assetsDirectory),
        };

        // The overlay reads its font from the assets and keeps its window settings next to the executable, like the log.
        std::expected<UI::DebugOverlay, std::string> debugOverlay =
            UI::DebugOverlay::Create(*window, assetsDirectory, Platform::GetExecutableDirectory());
        if (!debugOverlay.has_value())
            return std::unexpected(debugOverlay.error());
        startSteps.Finish("debug overlay");

        std::expected<UI::GameUI, std::string> gameUI = UI::GameUI::Create(*window, assetsDirectory);
        if (!gameUI.has_value())
            return std::unexpected(gameUI.error());
        startSteps.Finish("game interface");

        // Without a sound card the engine still works, silently (see Audio::AudioEngine), so it cannot stop the start.
        Audio::AudioEngine audio = audioStarting.get();
        startSteps.Finish("waiting for the audio");

        // The rest of the time the map took (see mapLoading above).
        std::expected<World::MapData, std::string> map = mapLoading.get();
        if (!map.has_value())
            return std::unexpected(map.error());
        startSteps.Finish("waiting for the map file");
        Core::Log::Write(LogCategory::Core, LogLevel::Info, "Start-up steps: {}", startSteps.GetText());

        return Application(std::move(*SDLLibrary), std::move(*window), std::move(audio), std::move(renderAssets), *map,
                           std::move(*debugOverlay), std::move(*gameUI), assetsDirectory, logHistory, options);
    }

    Application::Application(Platform::SDLLibrary SDLLibrary, Platform::Window window, Audio::AudioEngine audio,
                             Renderer::RenderAssets renderAssets, const World::MapData& map, UI::DebugOverlay debugOverlay,
                             UI::GameUI gameUI, std::filesystem::path assetsDirectory, Core::LogHistory& logHistory,
                             const LaunchOptions& options)
        : m_SDLLibrary(std::move(SDLLibrary))
        , m_window(std::move(window))
        , m_audio(std::move(audio))
        , m_renderAssets(std::move(renderAssets))
        , m_assetsDirectory(std::move(assetsDirectory))
        , m_projectAssetsDirectory(options.projectAssetsDirectory)
        , m_logHistory(&logHistory)
        , m_debugOverlay(std::move(debugOverlay))
        , m_gameUI(std::move(gameUI))
    {
        // How long every step takes, for the log (see Create).
        Core::StepTimes steps;
        m_systemShaders = Renderer::LoadSystemShaders(m_renderAssets.shaders);

        m_menuSceneRenderer.Load(m_renderAssets.textures);

        LoadSoundTuning();

        // The sounds of the menus: the interface group, heard in the pause too. Their pitch is hardly varied, so a value to
        // the left stays lower than one to the right. The sound of moving between items is much louder in its file than
        // the others: it is turned down to them.
        const auto loadMenuSound = [this](const std::string& path, float volume)
        {
            const Audio::SoundEventHandle handle =
                m_audio.LoadSoundEvent(path, 1, Audio::SoundGroup::Interface, Core::AssetLifetime::Global);
            if (Audio::SoundEvent* event = m_audio.GetSoundEvent(handle))
            {
                event->volume = volume;
                event->pitchVariation = 0.02f;
                // Room for a sound and the ones fading out under it (see MenuQuickSoundSpacing): taking the voice of a
                // sound still heard would cut it off with a click.
                event->maxVoices = 4;
            }
            return handle;
        };
        m_menuSounds.move = loadMenuSound("Sounds/UI/MenuItemSwitch", 0.3f);
        m_menuSounds.press = loadMenuSound("Sounds/UI/MenuItemPress", 1.0f);
        m_menuSounds.change = loadMenuSound("Sounds/UI/CarouselMove", 1.0f);
        m_menuSounds.paper = loadMenuSound("Sounds/UI/LetterOpen", 1.2f);

        // The fly and the crow of the main menu: the sounds of the place, placed around the ears; the pitch of each call is
        // chosen by MenuAmbience.
        const auto loadPlaceSound = [this](const std::string& path)
        {
            const Audio::SoundEventHandle handle =
                m_audio.LoadSoundEvent(path, 1, Audio::SoundGroup::Ambient, Core::AssetLifetime::Global);
            if (Audio::SoundEvent* event = m_audio.GetSoundEvent(handle))
            {
                event->pitchVariation = 0.0f;
                event->maxVoices = 2;
            }
            return handle;
        };
        m_menuSounds.fly = loadPlaceSound("Sounds/Ambient/FlyBuzzing");
        m_menuSounds.crow = loadPlaceSound("Sounds/Ambient/CrowCaw");

        // The fog volume, lit by the light probes once the level has them. Without it (its shader failed) the fog keeps the
        // color of the map everywhere.
        if (std::expected<Renderer::FogVolume, std::string> fogVolume =
                Renderer::FogVolume::Create(m_assetsDirectory / "Shaders" / "FogVolume.comp");
            fogVolume.has_value())
            m_fogVolume = std::move(*fogVolume);
        else
            Core::Log::Write(LogCategory::Renderer, LogLevel::Error, "Fog volume not created: {}", fogVolume.error());

        // The beams of the sun for every pixel. Without them (their shader failed) the fog volume holds the beams.
        if (std::expected<Renderer::SunShafts, std::string> sunShafts =
                Renderer::SunShafts::Create(m_assetsDirectory / "Shaders" / "SunShafts.comp");
            sunShafts.has_value())
            m_sunShafts = std::move(*sunShafts);
        else
            Core::Log::Write(LogCategory::Renderer, LogLevel::Error, "Sun shafts not created: {}", sunShafts.error());

        // The clouds of the sky; their noise is made in the background while the game starts.
        if (std::expected<Renderer::Clouds, std::string> clouds =
                Renderer::Clouds::Create(m_assetsDirectory / "Shaders" / "Clouds.comp");
            clouds.has_value())
            m_clouds = std::move(*clouds);
        else
            Core::Log::Write(LogCategory::Renderer, LogLevel::Error, "Clouds not created: {}", clouds.error());

        // The ambient occlusion. Without it (its shaders failed) the light from everywhere is not darkened in corners.
        if (std::expected<Renderer::AmbientOcclusion, std::string> ambientOcclusion = Renderer::AmbientOcclusion::Create(
                m_assetsDirectory / "Shaders" / "AmbientOcclusion.comp",
                m_assetsDirectory / "Shaders" / "AmbientOcclusionBlur.comp");
            ambientOcclusion.has_value())
            m_ambientOcclusion = std::move(*ambientOcclusion);
        else
            Core::Log::Write(LogCategory::Renderer, LogLevel::Error, "Ambient occlusion not created: {}",
                             ambientOcclusion.error());
        if (std::expected<Renderer::AmbientOcclusion, std::string> weaponAmbientOcclusion =
                Renderer::AmbientOcclusion::Create(m_assetsDirectory / "Shaders" / "AmbientOcclusion.comp",
                                                   m_assetsDirectory / "Shaders" / "AmbientOcclusionBlur.comp");
            weaponAmbientOcclusion.has_value())
            m_weaponAmbientOcclusion = std::move(*weaponAmbientOcclusion);

        // Eye adaptation. Without it the exposure stays the one of the Post effects window.
        if (std::expected<Renderer::EyeAdaptation, std::string> eyeAdaptation =
                Renderer::EyeAdaptation::Create(m_assetsDirectory / "Shaders" / "LuminanceHistogram.comp",
                                                m_assetsDirectory / "Shaders" / "EyeAdaptation.comp");
            eyeAdaptation.has_value())
            m_eyeAdaptation = std::move(*eyeAdaptation);
        else
            Core::Log::Write(LogCategory::Renderer, LogLevel::Error, "Eye adaptation not created: {}",
                             eyeAdaptation.error());

        // Bloom. Without it bright light has no glow.
        if (std::expected<Renderer::Bloom, std::string> bloom =
                Renderer::Bloom::Create(m_assetsDirectory / "Shaders" / "BloomDownsample.comp",
                                        m_assetsDirectory / "Shaders" / "BloomUpsample.comp");
            bloom.has_value())
            m_bloom = std::move(*bloom);
        else
            Core::Log::Write(LogCategory::Renderer, LogLevel::Error, "Bloom not created: {}", bloom.error());

        // Motion blur. Without it turning it on smears nothing.
        if (std::expected<Renderer::MotionBlur, std::string> motionBlur =
                Renderer::MotionBlur::Create(m_assetsDirectory / "Shaders" / "MotionBlur.comp");
            motionBlur.has_value())
            m_motionBlur = std::move(*motionBlur);
        else
            Core::Log::Write(LogCategory::Renderer, LogLevel::Error, "Motion blur not created: {}", motionBlur.error());

        // Temporal anti-aliasing. Without it the TAA of the settings leaves the edges as they are.
        if (std::expected<Renderer::TemporalAntiAliasing, std::string> temporalAntiAliasing =
                Renderer::TemporalAntiAliasing::Create(m_assetsDirectory / "Shaders" / "TemporalAntiAliasing.comp");
            temporalAntiAliasing.has_value())
            m_temporalAntiAliasing = std::move(*temporalAntiAliasing);
        else
            Core::Log::Write(LogCategory::Renderer, LogLevel::Error, "Temporal anti-aliasing not created: {}",
                             temporalAntiAliasing.error());

        if (std::expected<Renderer::Fsr3, std::string> fsr3 = Renderer::Fsr3::Create(m_assetsDirectory / "Shaders");
            fsr3.has_value())
            m_fsr3 = std::move(*fsr3);
        else
            Core::Log::Write(LogCategory::Renderer, LogLevel::Error, "FSR 3 not created: {}", fsr3.error());

        // The window passes its keyboard and mouse events to the game interface (after ImGui).
        m_window.SetRmlUiBackend(m_gameUI.GetPlatformBackend());

        // Entities are created here, not in Create(): the registry is a member, and the handles the components get from
        // m_renderAssets stay valid because they are numbers, not pointers. The level may show gameplay models (the shotgun
        // lying on the floor), so the store learns how they are split first.
        Gameplay::PrepareGameplayModels(m_renderAssets);
        steps.Finish("effects of the renderer");
        m_levelPath = ChooseFirstMapPath(options);
        std::future<LevelFiles> levelFiles =
            std::async(std::launch::async, &Application::ReadLevelFiles, m_assetsDirectory / m_levelPath);
        m_level = World::Level::Create(m_registry, m_renderAssets, map, m_levelPath);
        steps.Finish("level");
        LoadLevelLightmap(std::move(levelFiles));
        steps.Finish("lightmap");

        // The game opens on the splash, then the main menu; a run for measuring goes straight into the level, with no fade.
        m_isScreenshotRun = options.isScreenshot;
        m_recordingFramesLeft = options.recordedSeconds * RecordingFrameRate;
        if (StartsInLevel(options))
            m_screenFlow = ScreenFlow(GameScreen::Level, false);

        // --start: somewhere else than the map says, placed like an info_player_start there.
        if (options.startPlace.has_value())
            m_level.SetPlayerStart(MakePlayerStart(*options.startPlace));

        // The player appears where the map puts them. The free-fly camera waits at their eyes; F2 switches to it.
        // The sweep measures a view that stays the same, and the route walks the same way every time: no dogs running into
        // them.
        m_gameplay = Gameplay::CreateGameplayState(m_registry, m_level.GetPlayerStart(), m_audio, m_renderAssets);
        if (!options.isSweep && !options.isRoute)
            m_gameplay.monsters = Gameplay::SpawnMonsters(m_registry, m_renderAssets, m_level.GetMonsterStarts());
        m_gameplay.pickups = Gameplay::SpawnPickups(m_registry, m_renderAssets, m_level.GetPickupStarts());
        Gameplay::AnimateLevelModels(m_registry, m_renderAssets.models);

        // The episodes, for the Levels menu and the grade of the level.
        std::vector<std::string> episodeErrors;
        m_episodes = World::LoadEpisodes(m_assetsDirectory / EpisodesFolder, episodeErrors);
        for (const std::string& error : episodeErrors)
            Core::Log::Write(LogCategory::World, LogLevel::Error, "Episode not read: {}", error);

        // The saved settings, now that the player and their weapon are there to take theirs.
        m_renderSettings.isIntegratedGPU = Renderer::IsIntegratedGPU(Renderer::GetGraphicsDeviceInfo());
        LoadSettings();
        LoadGameOptions();

        // --flashlight: the light is on from the start (UpdateFlashlight places it at the eyes in the first frame).
        if (options.isFlashlightOn)
        {
            m_gameplay.flashlight.isFound = true;
            Gameplay::ToggleFlashlight(m_gameplay);
        }

        // --bake: a final (or, with --bake=draft, a draft) bake of the level from the first frame (see UpdateLightmapBake).
        if (options.isBake)
        {
            m_isBakeRun = true;
            m_lightmapControls.isDraft = options.isBakeDraft;
            m_lightmapControls.isBakeRequested = true;
        }

        // The sweep: the player stands where they start, the renderer goes through the steps (see UpdateRenderSweep).
        if (options.isSweep)
        {
            // Everything of the graphics options on at its highest, whatever the player chose (their file is not
            // touched): runs on any computer measure the same steps. The full size with TAA, no upscaling.
            UI::GraphicsOptions highest = m_options.graphics;
            highest.renderScale = 100;
            highest.upscaling = UI::GraphicsUpscaling::Bilinear;
            highest.antiAliasing = UI::GraphicsAntiAliasing::TAA;
            highest.shadows = UI::GraphicsQuality::High;
            // As the game is meant to look; the same cost either way.
            highest.areTexturesSmoothed = false;
            highest.areLightShaftsEnabled = true;
            highest.isAmbientOcclusionEnabled = true;
            highest.areWaterReflectionsEnabled = true;
            highest.areScreenReflectionsEnabled = true;
            highest.isBloomEnabled = true;
            highest.isMotionBlurEnabled = true;
            highest.isVignetteEnabled = true;
            highest.isChromaticAberrationEnabled = true;
            highest.isFilmGrainEnabled = true;
            UI::ApplyGraphicsOptions(highest, m_renderSettings);
            m_gameplay.isPlayerInvulnerable = true;
            m_renderSweep.emplace(m_renderSettings, options.sweepSteps);
            // The video card and the screen at the top of the report: it may come from a computer of a friend.
            const Renderer::GraphicsDeviceInfo device = Renderer::GetGraphicsDeviceInfo();
            m_renderSweep->SetDescription(std::format("{} ({}), the screen {} x {}", device.GPUName, device.driverVersion,
                                                      m_window.GetWidthInPixels(), m_window.GetHeightInPixels()));
            m_GPUFrameTimer.emplace();
            Core::Log::Write(LogCategory::Core, LogLevel::Info, "Render sweep started, input is ignored");
        }

        // The pictures of the hints: the game goes through their scenes by itself (see PrepareHintPicture).
        if (options.isHintPictures)
        {
            m_gameplay.isPlayerInvulnerable = true;
            m_gameplay.areMonstersFrozen = true;
            m_hintPictureOptions = m_options;
            m_hintTrialPlace = options.startPlace;
            m_hintFogWispCount = m_gameplay.fogWisps.settings.count;
            m_hintBloodCount = m_gameplay.effects.blood.settings.dropCount;
            m_hintLitterCount = m_gameplay.windLitter.settings.count;
            m_hintPictures.emplace(options.hintScenes);
            Core::Log::Write(LogCategory::Core, LogLevel::Info, "Pictures of the hints started, input is ignored");
        }

        // The route: the player walks through the level by themself (see FixedUpdate and UpdateRoute).
        if (options.isRoute)
        {
            m_gameplay.isPlayerInvulnerable = true;
            m_route.emplace(GetChapelRoute(), m_level.GetPlayerStart().yaw);
            m_GPUFrameTimer.emplace();
            Core::Log::Write(LogCategory::Core, LogLevel::Info, "Benchmark route started, input is ignored");
        }

        steps.Finish("gameplay and settings");
        Core::Log::Write(LogCategory::Core, LogLevel::Info, "Game set up in {:.0f} ms: {}", steps.GetTotalMilliseconds(),
                         steps.GetText());

        m_gameplay.packToPlace = options.packSize;

        // The benchmark: the dogs attack a player who never dies, until the game closes itself (see FixedUpdate).
        if (options.isBenchmark)
        {
            m_gameplay.isPlayerInvulnerable = true;
            m_benchmarkTicksLeft = BenchmarkDuration * SimulationTicksPerSecond;

            // The dogs find their way by the navmesh from the first tick, as in every run, however long it takes to build.
            m_level.FinishNavMesh();
            m_level.FinishModelHits();
            Core::Log::Write(LogCategory::Core, LogLevel::Info, "Benchmark: {} s, the player is invulnerable, input is ignored",
                             BenchmarkDuration);
        }
    }

    int Application::Run()
    {
        Core::Log::Write(LogCategory::Core, LogLevel::Info, "Main loop started");

        const Core::TimePoint loopStartTime = Core::Clock::now();
        Core::FrameTimer frameTimer(loopStartTime);
        Core::FrameStatistics frameStatistics;

        // One iteration is one frame.
        while (!m_window.IsCloseRequested())
        {
            const Core::TimePoint frameStartTime = Core::Clock::now();
            // A recording: every frame counts as long as it will be shown in the film.
            frameTimer.SetFixedDeltaTime(m_recordedFrameCount > 0 ? 1.0f / static_cast<float>(RecordingFrameRate) : 0.0f);
            if (m_hintPictures.has_value())
                frameTimer.SetFixedDeltaTime(1.0f / static_cast<float>(HintPictureRun::FrameRate));
            frameTimer.StartFrame(frameStartTime);

            // 1. Input: first the devices get this frame's input, then the actions are calculated from them.
            m_window.ProcessEvents(m_inputDevices);

            // The benchmark plays with nobody at the controls: a touched key or mouse would make two runs differ. The
            // window still closes from its close button, which is not input of the game.
            if (m_benchmarkTicksLeft.has_value() || m_renderSweep.has_value() || m_route.has_value() ||
                m_hintPictures.has_value())
                m_inputDevices = {};

            m_actionStates.Update(m_inputDevices, m_inputBindings);
            m_frameDeltaTime = std::exchange(m_isFrameTimeSkipped, false) ? 0.0f : frameTimer.GetDeltaTime();
            UpdateFPSCounter();

            // 2. Everything that happens once per frame.
            Update();
            if (m_hintPictures.has_value())
                PrepareHintPicture();

            // On the loading screen nothing of the game runs and no scene is drawn: only the screen itself (the level
            // loads in Update, drawing it between its steps).
            if (m_screenFlow.GetScreen() == GameScreen::Loading)
            {
                RenderLoadingScreen(m_screenFlow.GetDarkness());
                Platform::SleepPrecisely(m_frameLimiter.GetWaitTime(frameStartTime, Core::Clock::now()));
                PROFILE_FRAME_MARK();
                continue;
            }

            // While the lightmap bakes, the game stands still and draws only the progress, four times a second: no ticks,
            // no world, no overlay. The baker uses every core, and on a laptop the CPU and the GPU share one limit of
            // power and heat, so a GPU that rests lets the CPU run faster. Update() still runs, so the bake ends (or is
            // cancelled) there and the game goes on in the next frame.
            if (m_lightmapBake.IsRunning())
            {
                RenderBakeScreen();
                std::this_thread::sleep_for(BakeScreenFrameTime);
                PROFILE_FRAME_MARK();
                continue;
            }

            // 3. The simulation in fixed ticks: 0, 1 or several per frame, depending on how long the frame was.
            //    The ticks of this frame read the input of this frame. A frame without ticks does not lose held keys
            //    (they are still held in the next frame), but a short press that starts and stops between two ticks
            //    would be lost, so presses that matter (jumping) are collected every frame in Update() (see
            //    Gameplay::PlayerController::CollectFrameInput).
            //    With the weapon wheel open the game runs slower: its time goes by more slowly than the real one.
            //    Outside the level (the menu) and while it is paused the game does not run at all.
            //    So does it at the moment of a picture of the hints.
            const bool isStopped = m_hintPictures.has_value() && m_hintPictures->GetCommand().isStopped;
            const float gameDeltaTime =
                IsInLevel() && !m_isPaused && !isStopped ? frameTimer.GetDeltaTime() * GetGameTimeScale() : 0.0f;
            const int tickCount = m_fixedTimestep.Advance(gameDeltaTime);
            for (int tick = 0; tick < tickCount; ++tick)
                FixedUpdate(m_fixedTimestep.GetTickDuration());

            // What only moves the picture moves every frame, after the ticks of this frame, so it is as smooth as the view.
            UpdateVisuals(gameDeltaTime);
            UpdateGamepadVibration();

            // A Debug build reads the shaders of the repository: a shader saved in the editor is used at once.
            if constexpr (Core::IsDebugBuild)
                ReloadChangedShaders(frameTimer.GetDeltaTime());

            frameStatistics.AddFrame(frameTimer.GetDeltaTime(), tickCount);

            // 4. Drawing and showing the frame, in a sweep with the settings of its step.
            if (m_renderSweep.has_value())
                m_renderSettings = m_renderSweep->GetSettings();
            Render(frameStatistics, frameTimer.GetDeltaTime());
            if (m_renderSweep.has_value())
                UpdateRenderSweep(frameTimer.GetDeltaTime());
            if (m_route.has_value())
                UpdateRoute(frameTimer.GetDeltaTime());

            // 5. With an FPS limit, the frame waits here until it has lasted 1 / limit seconds. The next frame then
            //    starts right on time, and its measured delta time includes this wait.
            {
                PROFILE_ZONE_NAMED("Wait for the FPS limit");
                Platform::SleepPrecisely(m_frameLimiter.GetWaitTime(frameStartTime, Core::Clock::now()));
            }

            // The end of a frame for the Tracy profiler: it cuts its timeline into frames here.
            PROFILE_FRAME_MARK();
        }

        // How long the game really ran, for the log file: when a log ends in a bug, it shows whether it came right after the
        // start or hours later. The difference of two time points, not a sum of delta times: FrameTimer counts a long frame
        // (a breakpoint, a dragged window) as only MaxDeltaTime.
        const double sessionSeconds = std::chrono::duration<double>(Core::Clock::now() - loopStartTime).count();
        Core::Log::Write(LogCategory::Core, LogLevel::Info, "Main loop finished after {:.1f} seconds", sessionSeconds);

        return 0;
    }

    float Application::GetGameTimeScale() const
    {
        const auto* weaponWheel = m_registry.try_get<Gameplay::WeaponWheel>(m_gameplay.player);
        return weaponWheel != nullptr ? Gameplay::CalculateWeaponWheelTimeScale(*weaponWheel) : 1.0f;
    }

    void Application::DrawWeaponWheel(glm::vec2 viewportSize)
    {
        const auto* wheel = m_registry.try_get<Gameplay::WeaponWheel>(m_gameplay.player);
        if (wheel == nullptr || wheel->openness <= 0.0f)
            return;

        // The wheel as the shader draws it: its place, and what every segment shows.
        const Gameplay::WeaponWheelLayout layout = Gameplay::CalculateWeaponWheelLayout(viewportSize);
        Renderer::WeaponWheelPicture picture{
            .center = layout.center,
            .outerRadius = layout.outerRadius,
            .innerRadius = layout.innerRadius,
            .pixelSize = layout.pixelSize,
            .openness = wheel->openness,
        };
        for (int segment = 0; segment < Gameplay::WeaponWheelSegmentCount; ++segment)
        {
            const auto index = static_cast<std::size_t>(segment);
            switch (Gameplay::FindSegmentState(m_registry, m_gameplay.player, segment))
            {
                case Gameplay::WeaponWheelSegmentState::Locked:
                    picture.looks[index] = Renderer::WheelSegmentLook::Locked;
                    break;
                case Gameplay::WeaponWheelSegmentState::Ready:
                    picture.looks[index] = Renderer::WheelSegmentLook::Ready;
                    break;
                case Gameplay::WeaponWheelSegmentState::Empty:
                    picture.looks[index] = Renderer::WheelSegmentLook::Empty;
                    break;
            }
            picture.lifts[index] = wheel->lifts[index];
            picture.reveals[index] = Gameplay::CalculateSegmentReveal(*wheel, segment);
        }
        if (const auto* weaponSwitch = m_registry.try_get<Gameplay::WeaponSwitch>(m_gameplay.player))
            picture.heldSegment = Gameplay::FindSegmentOfWeapon(weaponSwitch->held);

        // The pointer, once it has left the dead zone in the middle.
        if (glm::length(wheel->pointer) > wheel->settings.pointerDeadZone)
        {
            picture.pointerAngle = std::atan2(wheel->pointer.x, -wheel->pointer.y);
            picture.isPointerShown = true;
        }

        Renderer::GLDebugGroup group("Weapon wheel");
        m_renderStatistics.drawCallCount += m_weaponWheelRenderer.Draw(
            picture, viewportSize, m_renderAssets.shaders.Get(m_systemShaders.weaponWheel));
    }

    void Application::UpdateRenderSweep(float deltaTime)
    {
        // The passes of FSR 3 timed too, in the steps that use it.
        if (m_fsr3.has_value())
        {
            m_fsr3->SetPassTiming(true);
            for (const Renderer::Fsr3::PassTime& pass : m_fsr3->TakePassTimes())
                m_renderSweep->AddPassTime(pass.name, pass.milliseconds);
        }
        m_renderSweep->AddFrame(deltaTime, m_GPUFrameTimer->Collect());
        if (!m_renderSweep->IsDone() || m_window.IsCloseRequested())
            return;

        // Done: the report goes to the log and next to the executable, and the game closes.
        const std::string report = m_renderSweep->FormatReport();
        Core::Log::Write(LogCategory::Core, LogLevel::Info, "Render sweep finished:\n{}", report);
        const std::filesystem::path path = Platform::GetExecutableDirectory() / RenderSweepFileName;
        std::ofstream file(path, std::ios::binary);
        file << report;
        if (!file)
            Core::Log::Write(LogCategory::Core, LogLevel::Error, "Render sweep report not saved: {}", Core::ToUTF8String(path));
        m_window.RequestClose();
    }

    void Application::UpdateRoute(float deltaTime)
    {
        // The GPU timer is read every frame, so its answers do not pile up while the route warms up.
        const std::optional<float> GPUMilliseconds = m_GPUFrameTimer->Collect();
        if (!m_route->IsWarmingUp() && !m_route->IsDone())
            m_routeMeasurement.AddFrame(m_route->GetSection(), deltaTime, GPUMilliseconds);
        if (!m_route->IsDone() || m_window.IsCloseRequested())
            return;

        // Done: the report goes to the log and next to the executable, and the game closes.
        const std::optional<std::size_t> stuckStop = m_route->GetStuckStop();
        const std::string_view stuckSection = stuckStop.has_value() ? GetChapelRoute()[*stuckStop].section : "";
        if (stuckStop.has_value())
        {
            // Where, in map units (x east, y north), to find what is in the way in TrenchBroom.
            const glm::vec3 position = m_registry.get<Core::Transform>(m_gameplay.player).position;
            Core::Log::Write(LogCategory::Core, LogLevel::Warning,
                             "Benchmark route: the player got stuck at x {:.0f}, y {:.0f} on the way to stop {}",
                             position.x * Core::UnitsPerMeter, -position.z * Core::UnitsPerMeter, *stuckStop);
        }
        const std::string report = m_routeMeasurement.FormatReport(stuckSection);
        Core::Log::Write(LogCategory::Core, LogLevel::Info, "Benchmark route finished:\n{}", report);
        const std::filesystem::path path = Platform::GetExecutableDirectory() / RouteReportFileName;
        std::ofstream file(path, std::ios::binary);
        file << report;
        if (!file)
            Core::Log::Write(LogCategory::Core, LogLevel::Error, "Route report not saved: {}", Core::ToUTF8String(path));
        m_window.RequestClose();
    }

    void Application::UpdateScreens()
    {
        m_screenFlow.Update(m_frameDeltaTime);

        // The screen that has just begun, at full black. The loading screen starts over with the level it loads (the
        // loading itself waits until the screen is seen, below).
        if (const std::optional<GameScreen> begunScreen = m_screenFlow.TakeBegunScreen())
        {
            // The level restarted: reset at full black, before its sounds would go on with the pause ending.
            if (*begunScreen == GameScreen::Level && std::exchange(m_isLevelResetPending, false))
                ResetLevel();
            if (*begunScreen == GameScreen::Level)
                Gameplay::ReachStoryLevel(m_gameplay.letters, FindStoryLevel(m_levelPath));
            // Back in the main menu from a level: its scene again in place of the level (about 1 s at full black). Every
            // sound of the level is stopped first, before the pause ending would let them go on.
            if (*begunScreen == GameScreen::MainMenu && m_levelPath != MenuMapPath)
                LoadMenuScene();
            // Every screen begins with the game going on (the level from the pause menu to the main menu).
            SetPaused(false);
            m_gameUI.ShowSplash(*begunScreen == GameScreen::Splash);
            m_gameUI.ShowMainMenu(*begunScreen == GameScreen::MainMenu);
            m_gameUI.ShowLoadingScreen(*begunScreen == GameScreen::Loading);
            if (*begunScreen == GameScreen::Loading)
            {
                m_gameUI.SetLoadingLevel(DescribeLoadingLevel(StartMapPath));
                m_loadingScreenStart = Core::Clock::now();
                m_loadingProgress = 0.0f;
                m_isLevelLoaded = false;
            }
        }

        // The splash goes on to the menu after its time, or at once at a key or a button (seen it a hundred times).
        if (m_screenFlow.GetScreen() == GameScreen::Splash)
        {
            if (Input::WasAnyInputPressed(m_inputDevices) || m_screenFlow.GetTimeShown() >= SplashDuration)
                m_screenFlow.GoTo(GameScreen::MainMenu);
            return;
        }

        // The loading screen: once it has come out of the black, the level loads (the screen is drawn between the steps);
        // then any key or button goes on into it. A key held down during the loading does not: only one pressed after.
        if (m_screenFlow.GetScreen() == GameScreen::Loading)
        {
            m_gameUI.UpdateLoadingScreen(m_frameDeltaTime);
            if (!m_isLevelLoaded && m_screenFlow.GetTimeShown() > 0.0f)
            {
                LoadLevelOnLoadingScreen(StartMapPath);
                m_isLevelLoaded = true;
                m_gameUI.SetLevelLoaded();
            }
            else if (m_isLevelLoaded && !m_screenFlow.IsLeaving() && Input::WasAnyInputPressed(m_inputDevices))
            {
                m_screenFlow.GoTo(GameScreen::Level);
            }
            return;
        }

        // Quitting: the screen goes black, then the game closes; nothing else is done meanwhile.
        if (m_quitTime.has_value())
        {
            *m_quitTime += m_frameDeltaTime;
            if (*m_quitTime >= QuitFadeDuration)
                m_window.RequestClose();
            return;
        }

        // A key of KEY BINDINGS waiting: the first key or button of the mouse pressed is its new one; Esc leaves it. The
        // menu is the main menu on its screen, or the pause menu over the paused level (with the options over either).
        const Input::Mouse& mouse = m_inputDevices.mouse;
        const bool isMenuShown = (m_screenFlow.GetScreen() == GameScreen::MainMenu || (IsInLevel() && m_isPaused)) &&
                                 !m_screenFlow.IsLeaving();
        if (isMenuShown && m_gameUI.IsMenuWaitingForInput())
            TakeBindingInput();
        // The button that opened the letters closes them too; but in the journal the D-pad down of a gamepad moves the
        // selection.
        else if (isMenuShown && m_gameUI.AreLettersShown() &&
                 m_actionStates.WasActionStarted(Input::Action::OpenLetters) &&
                 !(m_gameUI.IsLettersJournalShown() &&
                   m_inputDevices.gamepad.WasButtonPressed(Input::GamepadButton::DPadDown)))
            m_gameUI.GoBackInMenu();
        // The keys of the menu: the arrows (the D-pad) move its selection, Enter (A) presses it, Esc (B) goes back a page,
        // Delete empties a key of KEY BINDINGS; the wheel scrolls its list. The Menu button of the gamepad, which paused the
        // game, lets it go on from any page of the pause menu.
        else if (isMenuShown)
        {
            const Input::Keyboard& keyboard = m_inputDevices.keyboard;
            const Input::Gamepad& gamepad = m_inputDevices.gamepad;
            if (keyboard.WasKeyPressed(Input::Key::Delete))
                m_gameUI.ClearBindingInMenu();
            m_gameUI.ScrollMenu(mouse.GetWheelMovement());
            if (keyboard.WasKeyPressed(Input::Key::Up) || gamepad.WasButtonPressed(Input::GamepadButton::DPadUp))
                m_gameUI.MoveInMenu(-1);
            if (keyboard.WasKeyPressed(Input::Key::Down) || gamepad.WasButtonPressed(Input::GamepadButton::DPadDown))
                m_gameUI.MoveInMenu(1);
            if (keyboard.WasKeyPressed(Input::Key::Left) || gamepad.WasButtonPressed(Input::GamepadButton::DPadLeft))
                m_gameUI.ChangeInMenu(-1);
            if (keyboard.WasKeyPressed(Input::Key::Right) || gamepad.WasButtonPressed(Input::GamepadButton::DPadRight))
                m_gameUI.ChangeInMenu(1);
            if (keyboard.WasKeyPressed(Input::Key::Enter) || keyboard.WasKeyPressed(Input::Key::KeypadEnter) ||
                gamepad.WasButtonPressed(Input::GamepadButton::South))
                m_gameUI.PressInMenu();
            if (keyboard.WasKeyPressed(Input::Key::Escape) || gamepad.WasButtonPressed(Input::GamepadButton::East))
                m_gameUI.GoBackInMenu();
            if (m_isPaused && gamepad.WasButtonPressed(Input::GamepadButton::Start))
                m_gameUI.ResumeFromPauseMenu();
        }

        // With a gamepad in the hands the cursor is in the way: it is hidden until the mouse moves, unless a debug window
        // needs it. After the presses above: the first press of the D-pad selects the first item, not the second.
        const bool isGamepadInUse = m_inputDevices.deviceInUse == Input::DeviceInUse::Gamepad;
        m_window.SetCursorVisible(!isGamepadInUse || m_debugOverlay.IsVisible() || m_debugOverlay.IsConsoleOpen());
        if (isMenuShown && isGamepadInUse)
            m_gameUI.UseGamepadInMenu();
        bool isMouseButtonHeld = false;
        for (int button = 1; button <= 5; ++button)
            isMouseButtonHeld = isMouseButtonHeld || mouse.IsButtonHeld(static_cast<Input::MouseButton>(button));
        m_gameUI.SetMenuMouseHeld(isMouseButtonHeld);
        // The gamepad drawn on the GAMEPAD tab lights the buttons held.
        m_gameUI.SetMenuGamepad(m_inputDevices.gamepad);

        // A choice of the main menu, unless the menu is already on its way out (a second click). The menu moves by the
        // real time of the frame: the game itself stands still behind it.
        m_gameUI.UpdateMainMenu(m_frameDeltaTime);
        m_gameUI.UpdatePauseMenu(m_frameDeltaTime);
        m_gameUI.UpdateLetters(m_frameDeltaTime);
        UpdateOptions();
        PlayMenuSounds();

        // A choice of the pause menu: RESUME (or Esc) goes on with the game; RESTART starts the level again and RETURN TO
        // MAIN MENU leaves it, both through the black (the pause ends as the screen begins).
        const UI::PauseMenuChoice pauseChoice = m_gameUI.TakePauseMenuChoice();
        if (m_isPaused && IsInLevel() && !m_screenFlow.IsLeaving())
        {
            if (pauseChoice == UI::PauseMenuChoice::Resume)
                SetPaused(false);
            else if (pauseChoice == UI::PauseMenuChoice::RestartLevel)
                RestartLevel();
            else if (pauseChoice == UI::PauseMenuChoice::MainMenu)
                m_screenFlow.GoTo(GameScreen::MainMenu);
        }

        // A letter closed: on with the game.
        if (m_gameUI.TakeLettersClosing())
            SetPaused(false);

        const UI::MainMenuChoice choice = m_gameUI.TakeMainMenuChoice();
        if (m_screenFlow.IsLeaving() || m_screenFlow.GetScreen() != GameScreen::MainMenu)
            return;
        if (choice == UI::MainMenuChoice::NewGame)
        {
            Gameplay::ForgetWeapons(m_registry.get<Gameplay::WeaponSwitch>(m_gameplay.player));
            Gameplay::ForgetLetters(m_gameplay.letters);
            Gameplay::ForgetFlashlight(m_gameplay, m_registry);
            m_screenFlow.GoTo(GameScreen::Loading);
        }
        else if (choice == UI::MainMenuChoice::Quit)
            m_quitTime = 0.0f;
    }

    bool Application::IsInLevel() const noexcept
    {
        return m_screenFlow.GetScreen() == GameScreen::Level;
    }

    void Application::SetPaused(bool isPaused)
    {
        if (isPaused == m_isPaused)
            return;
        StopGame(isPaused);
        m_gameUI.ShowPauseMenu(isPaused);
        if (!isPaused)
            m_gameUI.CloseLetters();
    }

    void Application::OpenFoundLetter()
    {
        const World::Episode* episode = FindEpisode(m_levelPath);
        if (episode == nullptr)
            return;
        const auto level = static_cast<std::size_t>(
            std::ranges::find(episode->levelPaths, m_levelPath) - episode->levelPaths.begin());
        const std::optional<std::string> text = ReadLetter(*episode, level);
        if (!text.has_value())
            return;

        StopGame(true);
        m_gameUI.ShowFoundLetter(*text);
        // Its hint has done its work: it does not come back when the letter is closed.
        Gameplay::HideHint(m_gameplay.letters.hint);
    }

    void Application::OpenLettersJournal()
    {
        // The episodes of the story in their order; one not made yet, and a level not reached, have no name to show.
        UI::Journal journal;
        std::size_t episodeIndex = 0;
        for (const World::Episode& episode : m_episodes)
        {
            if (!episode.isInStory || episodeIndex >= journal.size())
                continue;
            UI::JournalEpisode& row = journal[episodeIndex];
            for (std::size_t level = 0; level < row.letters.size() && level < episode.levelPaths.size(); ++level)
            {
                const Gameplay::LetterRecord& record = m_gameplay.letters.records[episodeIndex][level];
                if (!record.isLevelReached)
                    continue;
                row.name = episode.name;
                row.letters[level].levelName = World::GetLevelTitle(episode, level);
                if (!record.isFound)
                    continue;
                if (std::optional<std::string> text = ReadLetter(episode, level))
                {
                    row.letters[level].isFound = true;
                    row.letters[level].text = std::move(*text);
                }
            }
            ++episodeIndex;
        }

        StopGame(true);
        m_gameUI.ShowLettersJournal(std::move(journal));
    }

    std::optional<std::string> Application::ReadLetter(const World::Episode& episode, std::size_t level) const
    {
        if (level >= episode.letterPaths.size())
        {
            Core::Log::Write(LogCategory::UI, LogLevel::Warning, "No letter is written for level {} of {}", level + 1,
                             episode.name);
            return std::nullopt;
        }
        std::expected<std::string, std::string> text = Core::ReadTextFile(m_assetsDirectory / episode.letterPaths[level]);
        if (!text.has_value())
        {
            Core::Log::Write(LogCategory::UI, LogLevel::Warning, "Letter not read: {}", text.error());
            return std::nullopt;
        }
        return std::move(*text);
    }

    std::optional<Gameplay::StoryLevel> Application::FindStoryLevel(std::string_view levelPath) const
    {
        int episodeIndex = 0;
        for (const World::Episode& episode : m_episodes)
        {
            if (!episode.isInStory)
                continue;
            const auto found = std::ranges::find(episode.levelPaths, levelPath);
            const auto level = static_cast<int>(found - episode.levelPaths.begin());
            if (found != episode.levelPaths.end() && episodeIndex < Gameplay::StoryEpisodeCount &&
                level < Gameplay::LevelsPerEpisode)
                return Gameplay::StoryLevel{.episode = episodeIndex, .level = level};
            ++episodeIndex;
        }
        return std::nullopt;
    }

    void Application::StopGame(bool isStopped)
    {
        m_isPaused = isStopped;
        m_audio.SetGamePaused(isStopped);
        // Every pause keeps the frame of its own moment.
        m_pauseBackdrop.Forget();
        // The FPS counter starts its second again: the frames of the pause (hundreds a second, nothing drawn but its
        // frozen frame) would make the first number after it far too high, and the other way round.
        m_countedFrames = 0;
        m_countedTime = 0.0f;
        Core::Log::Write(LogCategory::Core, LogLevel::Info, "{}", isStopped ? "Game paused" : "Game goes on");
    }

    void Application::Update()
    {
        PROFILE_ZONE();

        // Paused before this frame: Esc then goes to the pause menu (back a page, or on with the game), not to pause again.
        const bool wasPaused = m_isPaused;
        UpdateScreens();
        UpdateMenuBackground();

        if (m_isLevelReloadRequested)
        {
            m_isLevelReloadRequested = false;
            ReloadLevel();
        }

        // The Levels menu: another level, or this one from the start (the level as the map is, the player at its start
        // with full health).
        if (!m_requestedLevelPath.empty())
            ChangeLevel(std::exchange(m_requestedLevelPath, std::string()));
        if (std::exchange(m_isLevelRestartRequested, false) && ReloadLevel())
            Gameplay::RespawnPlayer(m_gameplay, m_registry, m_level.GetPlayerStart());

        UpdateLightmapBake();
        SaveRequestedSettings();

        // Dead, with GAME OVER on the screen: any key or button starts the level again (see PlayerDeath). Not
        // through the debug overlay or the console, which take the keys for themselves.
        if (IsInLevel() && !m_isPaused && !m_screenFlow.IsLeaving() &&
            Gameplay::CanRestartAfterDeath(m_gameplay.playerDeath) && Input::WasAnyInputPressed(m_inputDevices) &&
            !m_debugOverlay.IsVisible() && !m_debugOverlay.IsConsoleOpen())
            RestartLevel();

        // Actions of the application itself (not of the game), so they are handled here.
        // Esc in the level pauses the game (the pause menu goes on with it, see UpdateScreens); the window losing the focus
        // (Alt+Tab) pauses it too, and so does the gamepad in use getting disconnected, so nothing happens to the player
        // meanwhile. Not while dead (GAME OVER waits for any
        // key), nor while the console takes the keys, nor while the screen leaves the level. On the splash Esc skips it,
        // like any key; in the menus it goes back a page.
        const bool canPause = IsInLevel() && !wasPaused && !m_screenFlow.IsLeaving() &&
                              !Gameplay::IsPlayerDead(m_gameplay) && !m_debugOverlay.IsConsoleOpen();
        if (canPause && (m_actionStates.WasActionStarted(Input::Action::Pause) || m_inputDevices.hasLostFocus ||
                         m_inputDevices.hasLostGamepad))
            SetPaused(true);
        // The letter just found, while its hint is seen; else the journal of all of them.
        else if (canPause && m_actionStates.WasActionStarted(Input::Action::OpenLetters))
        {
            if (Gameplay::CalculateHintOpacity(m_gameplay.letters.hint) > 0.0f)
                OpenFoundLetter();
            else
                OpenLettersJournal();
        }

        // Alt+Enter, like in most Windows games: windowed <-> borderless. Exclusive fullscreen is chosen only in the menu, so
        // from it the shortcut goes to windowed.
        if (m_actionStates.WasActionStarted(Input::Action::ToggleScreenMode))
        {
            // The options follow (and are saved): the next start opens the window as the player left it.
            const bool isWindowed = m_window.GetScreenMode() == Platform::ScreenMode::Windowed;
            m_options.display.windowMode = isWindowed ? Platform::ScreenMode::Borderless : Platform::ScreenMode::Windowed;
            m_options.display.resolution = UI::GetDefaultResolution(m_options.display.windowMode,
                                                                    m_window.GetDisplayResolutions());
            // Saved with whatever else the menu has changed, so the menu has nothing left to save.
            ApplyGameOptions(m_options);
            SaveGameOptions();
            m_gameUI.SetMenuOptions(m_options);
        }

        if (m_actionStates.WasActionStarted(Input::Action::ToggleDebugOverlay))
            m_debugOverlay.ToggleVisibility();

        if (m_actionStates.WasActionStarted(Input::Action::ToggleConsole))
            m_debugOverlay.ToggleConsole();

        // The keys of the player and of the free-fly camera work only in the level, and not while it is paused.
        const bool isInLevel = IsInLevel() && !m_isPaused;
        if (isInLevel && m_actionStates.WasActionStarted(Input::Action::ToggleFreeFlyCamera))
            Gameplay::ToggleFreeFlyCamera(m_gameplay, m_registry);

        if (isInLevel && m_actionStates.WasActionStarted(Input::Action::ToggleFlashlight) &&
            Gameplay::ToggleFlashlight(m_gameplay))
            m_audio.Play(m_gameplay.flashlight.clickSound);

        if (isInLevel && m_actionStates.WasActionStarted(Input::Action::CopyPlace))
            CopyPlayerPlace();

        // The mouse is captured (hidden, locked inside the window, reporting only movement) while it turns a view: always
        // while playing, unless the debug overlay or the console is open and needs the cursor; and while LookAroundMode
        // is active (the right mouse button), like in the Unity and Unreal editors. Capturing is done here because the
        // window belongs to the application; the controllers only turn views.
        const bool isPlayerControlled = m_gameplay.controlMode == Gameplay::ControlMode::Player;
        // Not while the lightmap bakes either: the game is paused then, and the cursor is needed for its Cancel button.
        // In the menu the cursor is always free, for the menu.
        const bool isPlaying = isInLevel && isPlayerControlled && !m_debugOverlay.IsVisible() &&
                               !m_debugOverlay.IsConsoleOpen() && !m_lightmapBake.IsRunning();
        const bool shouldCaptureMouse =
            isPlaying || (isInLevel && m_actionStates.IsActionActive(Input::Action::LookAroundMode));

        // Switching into relative mode can report one big jump of movement in that frame: it is not used for turning.
        const bool isCaptureStarting = shouldCaptureMouse && !m_isMouseCaptured;
        if (shouldCaptureMouse != m_isMouseCaptured)
        {
            m_window.SetRelativeMouseMode(shouldCaptureMouse);
            m_isMouseCaptured = shouldCaptureMouse;
        }

        // Turning follows the mouse every frame, not in ticks: it uses the mouse movement of this frame, which does not
        // depend on time. In ticks, the movement of a frame without ticks would be lost and applied twice in a frame
        // with two ticks. Only what is controlled now turns.
        const bool doesMouseTurnPlayer = m_isMouseCaptured && !isCaptureStarting;
        const glm::vec2 mouseMovement = doesMouseTurnPlayer ? ShapeMouseMovement(m_inputDevices.mouse.GetMovement())
                                                            : glm::vec2(0.0f);

        // Nothing of the game is controlled from the menu, nor while it is paused.
        if (!isInLevel)
        {
            m_canPlayerShoot = false;
            return;
        }

        Gameplay::UpdateHint(m_gameplay.letters.hint, m_frameDeltaTime);
        Gameplay::UpdateHint(m_gameplay.flashlight.hint, m_frameDeltaTime);

        // The weapon wheel, open while Q is held: then the mouse points at a weapon instead of turning the view, and the
        // player does not shoot. It counts real time: the game slows down while it is open (see GetGameTimeScale).
        const bool canUseWeapons = isPlaying && !Gameplay::IsPlayerDead(m_gameplay);
        auto* weaponWheel = m_registry.try_get<Gameplay::WeaponWheel>(m_gameplay.player);
        if (weaponWheel != nullptr)
        {
            // The wheel is updated every frame; only a change of choice while it was already open makes a sound (not the
            // choice made as it opens).
            const bool wasOpen = weaponWheel->isOpen;
            const bool hasChoiceChanged =
                Gameplay::UpdateWeaponWheel(*weaponWheel, m_registry, m_gameplay.player,
                                            canUseWeapons && m_actionStates.IsActionActive(Input::Action::OpenWeaponWheel),
                                            mouseMovement, m_frameDeltaTime, m_inputDevices.gamepad.GetRightStick()) &&
                wasOpen;

            // The pointer came to another segment (not the choice made as the wheel opens): a sound of its own pitch.
            // And a light tick in the hands.
            if (hasChoiceChanged)
            {
                m_audio.Play(weaponWheel->sounds.hover, std::nullopt, false, 1.0f,
                             Gameplay::CalculateWheelHoverPitch(weaponWheel->chosen));
                Gameplay::StartVibration(m_gameplay.vibration, Gameplay::VibrationEvent::WheelSegment);
            }

            // The world sounds slowed down and muffled while it is open, as it looks slowed down and blurred.
            m_audio.SetSlowMotion(GetGameTimeScale(), Gameplay::CalculateWeaponWheelMuffle(*weaponWheel));
        }
        const bool isWheelOpen = weaponWheel != nullptr && weaponWheel->isOpen;

        // The right stick turns the view by its push over the time of the frame. In the wheel it points at a weapon, and
        // for a moment after it the view stays: the thumb is still on its way back from the weapon chosen.
        constexpr float StickPauseAfterWheel = 0.2f;
        m_stickLookPause = isWheelOpen ? StickPauseAfterWheel : std::max(m_stickLookPause - m_frameDeltaTime, 0.0f);
        const glm::vec2 rightStick = m_stickLookPause > 0.0f ? glm::vec2(0.0f) : m_inputDevices.gamepad.GetRightStick();
        glm::vec2 stickTurn =
            ShapeStickTurn(Gameplay::UpdateStickLook(m_gameplay.stickLook, rightStick, m_frameDeltaTime));

        // Near an enemy the stick is helped to aim (see AimAssist); the mouse needs no help. The monsters are where the last
        // frame drew them: the ticks of this one come after the input.
        const bool isAimAssisted =
            canUseWeapons && !isWheelOpen && m_inputDevices.deviceInUse == Input::DeviceInUse::Gamepad;
        if (isAimAssisted)
        {
            const bool isSteering =
                rightStick != glm::vec2(0.0f) || m_inputDevices.gamepad.GetLeftStick() != glm::vec2(0.0f);
            stickTurn = Gameplay::UpdateAimAssist(m_gameplay, m_registry, stickTurn, isSteering,
                                                  m_fixedTimestep.GetInterpolationFactor(), m_frameDeltaTime);
        }
        else
        {
            Gameplay::ResetAimAssist(m_gameplay.aimAssist);
        }

        Gameplay::UpdatePlayerLook(m_gameplay, m_registry, m_actionStates, isWheelOpen ? glm::vec2(0.0f) : mouseMovement,
                                   stickTurn);
        Gameplay::UpdateFreeFlyCameraLook(m_gameplay, m_registry, m_actionStates, m_inputDevices.mouse, stickTurn);

        // The player shoots only while playing (and alive): a click on the debug overlay or in the console is not a shot.
        // The shot of a picture of the hints does not wait for the mouse.
        const bool isShotDue = m_hintPictures.has_value() && m_hintPictures->GetCommand().isShotDue;
        m_canPlayerShoot = (canUseWeapons && !isWheelOpen) || isShotDue;
        Gameplay::CollectWeaponInput(m_gameplay, m_registry, m_actionStates, m_canPlayerShoot,
                                     m_inputDevices.mouse.GetWheelMovement() *
                                         UI::GetWheelDirection(m_options.controls.mouse.wheel));
    }

    UI::ButtonPrompt Application::DescribePrompt(Input::Action action) const
    {
        if (m_inputDevices.deviceInUse == Input::DeviceInUse::Gamepad)
            return {.key = {}, .gamepad = m_inputDevices.gamepad.GetKind()};

        // The first key or button of the mouse bound to it.
        for (const Input::InputBinding& binding : m_inputBindings.GetBindings(action))
            if (std::holds_alternative<Input::Key>(binding) || std::holds_alternative<Input::MouseButton>(binding))
                return {.key = Input::FormatBinding(binding), .gamepad = std::nullopt};
        return {};
    }

    void Application::FixedUpdate(float tickDuration)
    {
        PROFILE_ZONE();

        // First of all: remember where every interpolated entity is before this tick moves anything.
        Core::StorePreviousTransforms(m_registry);

        // The navmesh is built in the background after the level is loaded: the monsters use it once it is done.
        m_level.CollectNavMesh();
        m_level.CollectModelHits();

        // Characters collide with clip; shots and sight go through it (see World::IsClipBrush).
        const World::BrushSet brushes = m_level.GetCollisionBrushes();
        const World::BrushSet shotBrushes = m_level.GetShotBrushes();
        // The route walks the player: it looks where the route says and holds "forward" as a player would.
        if (m_route.has_value())
        {
            const glm::vec3 position = m_registry.get<Core::Transform>(m_gameplay.player).position;
            const RouteCommand command = m_route->Tick(position, tickDuration);
            m_registry.get<Gameplay::LookAngles>(m_gameplay.player) = {.yaw = command.yaw, .pitch = command.pitch};
            m_actionStates.SetActionActive(Input::Action::MoveForward, command.isWalking);
        }
        Gameplay::UpdatePlayer(m_gameplay, m_registry, m_actionStates, brushes, tickDuration);
        Gameplay::UpdatePlayerSounds(m_gameplay, m_registry, shotBrushes, m_audio, tickDuration);
        m_gameplay.shotTargets = m_level.GetShotTargets();
        Gameplay::UpdateWeapon(m_gameplay, m_registry, m_actionStates, m_canPlayerShoot, shotBrushes,
                               m_renderAssets.models, m_audio, tickDuration);
        Gameplay::UpdateFreeFlyCamera(m_gameplay, m_registry, m_actionStates, brushes,
                                      m_collisionSettings.doesCameraCollide, tickDuration);
        // Dogs asked for in the Enemies window, in front of the player.
        for (; m_gameplay.dogsToPlace > 0; --m_gameplay.dogsToPlace)
        {
            const World::MonsterStart start = Gameplay::PlaceDogInFront(
                m_registry.get<Core::Transform>(m_gameplay.player),
                m_registry.get<Physics::CharacterBody>(m_gameplay.player).halfExtents,
                m_registry.get<Gameplay::LookAngles>(m_gameplay.player).yaw, 2.0f);
            for (const entt::entity dog : Gameplay::SpawnMonsters(m_registry, m_renderAssets, std::span(&start, 1)))
                m_gameplay.monsters.push_back(dog);
        }
        // A pack of them, farther away.
        if (m_gameplay.packToPlace > 0)
        {
            const std::vector<World::MonsterStart> starts = Gameplay::PlaceDogPack(
                m_registry.get<Core::Transform>(m_gameplay.player),
                m_registry.get<Gameplay::LookAngles>(m_gameplay.player).yaw, std::exchange(m_gameplay.packToPlace, 0), brushes);
            for (const entt::entity dog : Gameplay::SpawnMonsters(m_registry, m_renderAssets, starts))
                m_gameplay.monsters.push_back(dog);
        }
        Gameplay::UpdateMonsters(m_gameplay, m_registry, brushes, shotBrushes, m_level.GetNavMesh(),
                                 m_renderAssets.models, m_audio, tickDuration);
        // The pickups asked for in the Player window, in front of the player.
        if (m_gameplay.arePickupsDue)
        {
            m_gameplay.arePickupsDue = false;
            const glm::vec3 feet =
                m_registry.get<Core::Transform>(m_gameplay.player).position -
                glm::vec3(0.0f, static_cast<float>(World::PlayerHalfExtents.y), 0.0f);
            const std::vector<World::PickupStart> starts =
                Gameplay::PlacePickupsInFront(feet, m_registry.get<Gameplay::LookAngles>(m_gameplay.player).yaw);
            for (const entt::entity pickup : Gameplay::SpawnPickups(m_registry, m_renderAssets, starts))
                m_gameplay.pickups.push_back(pickup);
        }
        Gameplay::UpdateSpinningEntities(m_registry, tickDuration);
        Gameplay::UpdatePickups(m_gameplay, m_registry, m_audio, tickDuration);

        // The benchmark ends after the same number of ticks in every run, however fast the frames are.
        if (m_benchmarkTicksLeft.has_value() && --*m_benchmarkTicksLeft <= 0)
            m_window.RequestClose();

        // Halfway, when the dogs are at the player, the frame is saved, to compare how the game looks between versions.
        if (m_benchmarkTicksLeft.has_value() && *m_benchmarkTicksLeft == BenchmarkDuration * SimulationTicksPerSecond / 2)
            m_isBenchmarkScreenshotDue = true;
    }

    void Application::UpdateVisuals(float deltaTime)
    {
        PROFILE_ZONE();

        // Behind the menu the game stands still (deltaTime 0), but the fires keep burning in real time.
        if (!IsInLevel())
        {
            Gameplay::UpdateFires(m_registry, m_gameplay.effects, m_frameDeltaTime);
            UpdateWindEffects(m_frameDeltaTime);
            return;
        }

        // On the route the view turns in ticks; drawn between the last two of them, it turns smoothly at any frame rate.
        if (m_route.has_value())
        {
            const RouteCommand look = m_route->Interpolate(m_fixedTimestep.GetInterpolationFactor());
            m_registry.get<Gameplay::LookAngles>(m_gameplay.player) = {.yaw = look.yaw, .pitch = look.pitch};
        }

        // The dying player's view, the weapon in the hands, the shake and kick of the view.
        Gameplay::UpdatePlayerDeath(m_gameplay, m_registry, m_audio, deltaTime);
        Gameplay::UpdateViewEffects(m_gameplay, m_registry, m_audio, deltaTime);

        // Animated models: their poses are only for the eyes.
        Gameplay::UpdateAnimators(m_registry, m_renderAssets.models, deltaTime);
        Gameplay::PoseLimpBodies(m_registry, m_renderAssets.models, m_fixedTimestep.GetInterpolationFactor());

        // The flames of the level: their flicker, sparks and smoke.
        Gameplay::UpdateFires(m_registry, m_gameplay.effects, deltaTime);

        // The shells fly out of the weapon as it is seen, and its flash lights the room from there: from the eyes between
        // the last two ticks.
        const Core::Transform eyes =
            Gameplay::CalculateViewTransform(m_gameplay, m_registry, m_fixedTimestep.GetInterpolationFactor());
        Gameplay::UpdateShells(m_gameplay, m_registry, eyes, m_level.GetShotBrushes(), m_audio, deltaTime);
        Gameplay::UpdateMuzzleLight(m_gameplay, m_registry, eyes, deltaTime);
        Gameplay::UpdateFlashlight(m_gameplay, m_registry, eyes, deltaTime);
        Gameplay::UpdateGibs(m_gameplay, m_registry, m_level.GetShotBrushes(), deltaTime);
        Gameplay::UpdateBlood(m_gameplay.effects.blood, m_level.GetShotTargets(), deltaTime);
        Gameplay::UpdateDamageReaction(m_gameplay, m_registry, m_audio, deltaTime);
        UpdateWindEffects(deltaTime);

        // After the crows have flown: one of them may call.
        const Gameplay::WorldSoundPlaces places{.walls = m_level.GetShotBrushes(),
                                                .water = m_level.GetOpenWater(),
                                                .crows = m_gameplay.crows,
                                                .models = m_renderAssets.models};
        if (deltaTime > 0.0f)
        {
            Gameplay::UpdateWorldSounds(m_gameplay.worldSounds, m_registry, places, eyes.position, m_audio, deltaTime);
            // Over the bodies the sounds have found.
            if (m_gameplay.worldSounds.bodies.has_value())
                Gameplay::UpdateFlies(m_gameplay.flies, *m_gameplay.worldSounds.bodies, eyes.position, deltaTime);
        }
    }

    void Application::UpdateWindEffects(float deltaTime)
    {
        const Core::Transform viewTransform =
            Gameplay::CalculateViewTransform(m_gameplay, m_registry, m_fixedTimestep.GetInterpolationFactor());
        const glm::vec3 eyes = viewTransform.position;
        const Gameplay::WindGround ground{.walls = m_level.GetShotBrushes(), .water = m_level.GetWaterBrushes()};
        Gameplay::UpdateFogWisps(m_gameplay.fogWisps, ground, eyes, m_windTime, deltaTime);

        // The trees leaves fall from: once for a level, which has just been filled with its models.
        if (m_gameplay.windLitter.isFillingDue)
            m_gameplay.windLitter.trees = Gameplay::CollectTrees(m_registry, m_renderAssets.models);
        Gameplay::UpdateWindLitter(m_gameplay.windLitter, ground, eyes, m_windTime, deltaTime);
        Gameplay::UpdateCrows(m_gameplay.crows, ground.walls, eyes, viewTransform.rotation * glm::vec3(0.0f, 0.0f, -1.0f),
                              m_windTime, deltaTime);
    }

    void Application::ReloadChangedShaders(float deltaTime)
    {
        PROFILE_ZONE();

        // Reading the write times of a dozen files is cheap, but not worth doing every frame.
        m_secondsSinceShaderCheck += deltaTime;
        if (m_secondsSinceShaderCheck < ShaderCheckInterval)
            return;
        m_secondsSinceShaderCheck = 0.0f;

        m_renderAssets.shaders.ReloadChangedPrograms();
    }

    bool Application::ReloadLevel(const std::function<void(float)>& reportProgress)
    {
        // How much of the loading is done, after every step. The shares are the times of the steps for Chapel, the largest
        // level: reading the map about 5%, building the level 57% (its own steps, see World::Level::Create), the lightmap
        // 36%, the monsters the rest.
        const auto report = [&reportProgress](float fraction)
        {
            if (reportProgress)
                reportProgress(fraction);
        };

        // The new map is read before anything is removed: a map with an error (for example saved in the middle of editing)
        // leaves the current level as it is.
        std::expected<World::MapData, std::string> map = World::LoadMapFile(m_assetsDirectory / m_levelPath);
        if (!map.has_value())
        {
            Core::Log::Write(LogCategory::World, LogLevel::Error, "Level not loaded: {}", map.error());

            return false;
        }
        report(0.05f);

        // The monsters first: their models belong to the level and are removed with it.
        Gameplay::DestroyMonsters(m_registry, m_gameplay.monsters);
        Gameplay::DestroyPickups(m_registry, m_gameplay.pickups);
        Gameplay::PutOutFlashlight(m_gameplay, m_registry);
        m_level.Unload(m_registry, m_renderAssets);
        Gameplay::ClearEffects(m_gameplay.effects);
        Gameplay::ClearShells(m_gameplay.shells, m_registry);
        Gameplay::ClearGibs(m_gameplay.gibs, m_registry);
        Gameplay::ClearFogWisps(m_gameplay.fogWisps);
        Gameplay::ClearWindLitter(m_gameplay.windLitter);
        Gameplay::ClearCrows(m_gameplay.crows);
        Gameplay::ClearWorldSounds(m_gameplay.worldSounds, m_audio);
        Gameplay::ClearFlies(m_gameplay.flies);
        m_lightmapBake.Cancel();
        std::future<LevelFiles> levelFiles =
            std::async(std::launch::async, &Application::ReadLevelFiles, m_assetsDirectory / m_levelPath);
        m_level = World::Level::Create(m_registry, m_renderAssets, *map, m_levelPath,
                                       [&report](float fraction) { report(0.05f + 0.57f * fraction); });
        LoadLevelLightmap(std::move(levelFiles), [&report](float fraction) { report(0.62f + 0.36f * fraction); });
        m_gameplay.monsters = Gameplay::SpawnMonsters(m_registry, m_renderAssets, m_level.GetMonsterStarts());
        m_gameplay.pickups = Gameplay::SpawnPickups(m_registry, m_renderAssets, m_level.GetPickupStarts(),
                                                     m_gameplay.flashlight.isFound);
        Gameplay::AnimateLevelModels(m_registry, m_renderAssets.models);
        report(1.0f);
        return true;
    }

    void Application::ResetLevel()
    {
        // The monsters first: their corpses and what they hold go with them.
        Gameplay::DestroyMonsters(m_registry, m_gameplay.monsters);
        // Taken or not, every pickup is created again below, where the map puts it.
        Gameplay::DestroyPickups(m_registry, m_gameplay.pickups);
        Gameplay::ClearEffects(m_gameplay.effects);
        Gameplay::ClearShells(m_gameplay.shells, m_registry);
        Gameplay::ClearGibs(m_gameplay.gibs, m_registry);
        Gameplay::ClearFogWisps(m_gameplay.fogWisps);
        Gameplay::ClearWindLitter(m_gameplay.windLitter);
        Gameplay::ClearCrows(m_gameplay.crows);
        Gameplay::ClearWorldSounds(m_gameplay.worldSounds, m_audio);
        Gameplay::ClearFlies(m_gameplay.flies);
        // Every sound, so nothing of the fight before is heard over the start (the screen is black: no sound of the
        // interface is cut off either).
        m_audio.StopAll();
        m_gameplay.monsters = Gameplay::SpawnMonsters(m_registry, m_renderAssets, m_level.GetMonsterStarts());
        m_gameplay.pickups = Gameplay::SpawnPickups(m_registry, m_renderAssets, m_level.GetPickupStarts(),
                                                     m_gameplay.flashlight.isFound);
        Gameplay::RespawnPlayer(m_gameplay, m_registry, m_level.GetPlayerStart());
        Core::Log::Write(LogCategory::World, LogLevel::Info, "Level {} reset", m_levelPath);
    }

    void Application::LoadMenuScene()
    {
        m_audio.StopAll();
        ChangeLevel(MenuMapPath);
        m_isFrameTimeSkipped = true;
    }

    void Application::UpdateMenuBackground()
    {
        // Leaving the main menu is always towards a level (NEW GAME); leaving the splash is towards the main menu, where the
        // theme goes on.
        const GameScreen screen = m_screenFlow.GetScreen();
        const bool isInMenu = screen == GameScreen::Splash || (screen == GameScreen::MainMenu && !m_screenFlow.IsLeaving());
        const bool isWanted = isInMenu && !m_quitTime.has_value();

        // The wind of the level: from when it is seen until the screen starts to leave it.
        const bool isLevelWindWanted = screen == GameScreen::Level && !m_screenFlow.IsLeaving() && !m_quitTime.has_value();
        if (isLevelWindWanted && !m_isLevelWindPlaying)
            m_audio.PlayStream(Audio::Stream::Ambience, MenuWindPath, LevelWindFadeInSeconds, LevelWindVolume);
        else if (!isLevelWindWanted && m_isLevelWindPlaying)
            m_audio.StopStream(Audio::Stream::Ambience, MenuMusicFadeOutSeconds);
        m_isLevelWindPlaying = isLevelWindWanted;

        if (isWanted && !m_isMenuBackgroundPlaying)
        {
            m_audio.PlayStream(Audio::Stream::Music, MenuMusicPath, MenuMusicFadeInSeconds);
            m_audio.PlayStream(Audio::Stream::Ambience, MenuWindPath, MenuMusicFadeInSeconds);
            m_menuAmbience.Restart();
        }
        else if (!isWanted && m_isMenuBackgroundPlaying)
        {
            m_audio.StopStream(Audio::Stream::Music, MenuMusicFadeOutSeconds);
            m_audio.StopStream(Audio::Stream::Ambience, MenuMusicFadeOutSeconds);
        }
        m_isMenuBackgroundPlaying = isWanted;
        if (!isWanted)
            return;

        // A fly or a crow, now and then: placed around the ears as the menu camera looks, along the ground (the ears may
        // look a little up or down; the sounds stay level with the ground).
        const std::optional<MenuAmbience::Call> call = m_menuAmbience.Update(m_frameDeltaTime);
        if (!call.has_value())
            return;
        glm::vec3 ahead = m_audio.GetListenerForward();
        ahead.y = 0.0f;
        ahead = glm::length(ahead) > 0.001f ? glm::normalize(ahead) : glm::vec3(0.0f, 0.0f, -1.0f);
        const glm::vec3 up(0.0f, 1.0f, 0.0f);
        const glm::vec3 right = glm::cross(ahead, up);
        const glm::vec3 position =
            m_audio.GetListenerPosition() + right * call->offset.x + up * call->offset.y + ahead * call->offset.z;
        const Audio::SoundEventHandle sound =
            call->kind == MenuAmbience::Kind::Fly ? m_menuSounds.fly : m_menuSounds.crow;
        m_audio.Play(sound, position, false, call->volume, call->pitch);
    }

    void Application::PlayMenuSounds()
    {
        for (const UI::MenuSound sound : m_gameUI.TakeMenuSounds())
        {
            // Felt in the hands too: whatever A did (BACK pressed with it as well), a little stronger, and every step up,
            // down, left or right that did something. Going back with B is only heard.
            if (m_inputDevices.gamepad.WasButtonPressed(Input::GamepadButton::South))
                Gameplay::StartVibration(m_gameplay.vibration, Gameplay::VibrationEvent::MenuPress);
            else if (sound != UI::MenuSound::Press && sound != UI::MenuSound::Back && sound != UI::MenuSound::Paper)
                Gameplay::StartVibration(m_gameplay.vibration, Gameplay::VibrationEvent::MenuMove);

            switch (sound)
            {
                case UI::MenuSound::Move:
                    PlayQuickMenuSound(m_lastMoveSound, m_menuSounds.move, 1.0f);
                    break;
                case UI::MenuSound::Press:
                    m_audio.Play(m_menuSounds.press);
                    break;
                case UI::MenuSound::Back:
                    m_audio.Play(m_menuSounds.press, std::nullopt, false, 1.0f, MenuBackPitch);
                    break;
                case UI::MenuSound::Increase:
                    PlayQuickMenuSound(m_lastChangeSound, m_menuSounds.change, 1.0f);
                    break;
                case UI::MenuSound::Decrease:
                    PlayQuickMenuSound(m_lastChangeSound, m_menuSounds.change, MenuDecreasePitch);
                    break;
                case UI::MenuSound::Paper:
                    m_audio.Play(m_menuSounds.paper);
                    break;
            }
        }
    }

    void Application::PlayQuickMenuSound(QuickMenuSound& last, Audio::SoundEventHandle sound, float pitch)
    {
        const Core::Clock::time_point now = Core::Clock::now();
        if (last.voice.startOrder != 0 && now - last.startTime < MenuQuickSoundSpacing)
            return;
        m_audio.FadeOut(last.voice, MenuQuickSoundFadeSeconds);
        last = {.voice = m_audio.Play(sound, std::nullopt, false, 1.0f, pitch), .startTime = now};
    }

    void Application::RestartLevel()
    {
        if (m_screenFlow.GoTo(GameScreen::Level))
            m_isLevelResetPending = true;
    }

    bool Application::IsLightBlocked(const glm::vec3& from, const glm::vec3& to)
    {
        // The key: both ends rounded to 10 cm, mixed into one number (FNV-1a over the six whole numbers). Two pairs that
        // gave the same number would share an answer; with 2^64 numbers and a few thousand pairs it does not happen.
        constexpr float Step = 0.1f;
        std::uint64_t key = 14695981039346656037ull;
        for (const float coordinate : {from.x, from.y, from.z, to.x, to.y, to.z})
        {
            key ^= static_cast<std::uint64_t>(static_cast<std::int64_t>(std::lround(coordinate / Step)));
            key *= 1099511628211ull;
        }
        if (const auto known = m_lightBlockedCache.find(key); known != m_lightBlockedCache.end())
            return known->second;

        constexpr double LampClearance = 0.3;
        const glm::dvec3 start(from);
        const glm::dvec3 end(to);
        const World::TraceResult trace = World::TraceBox(m_level.GetShotBrushes(), start, end, glm::dvec3(0.0));
        const double length = glm::distance(start, end);
        const bool isBlocked = !trace.startsInSolid && trace.fraction < 1.0 &&
                               trace.fraction * length < length - LampClearance;
        // The running dogs ask about new places all the time (a few dozen pairs a frame): past this many answers the cache
        // starts over, so an hour of play does not fill the memory with places they have long left.
        constexpr std::size_t MaximumCachedAnswers = 65536;
        if (m_lightBlockedCache.size() >= MaximumCachedAnswers)
            m_lightBlockedCache.clear();
        m_lightBlockedCache.emplace(key, isBlocked);
        return isBlocked;
    }

    Application::LevelFiles Application::ReadLevelFiles(const std::filesystem::path& mapPath)
    {
        return LevelFiles{.map = Core::ReadBinaryFile(mapPath),
                          .lightmap = Core::ReadBinaryFile(Baking::GetLightmapPath(mapPath))};
    }

    void Application::LoadLevelLightmap(std::future<LevelFiles> files, const std::function<void(float)>& reportProgress)
    {
        // After every step, how much is done: the shares are the times of the steps for Chapel (the file 138 ms, the
        // textures 324, the light probes 964).
        const auto report = [&reportProgress](float fraction)
        {
            if (reportProgress)
                reportProgress(fraction);
        };
        m_lightBlockedCache.clear();
        m_lightmapTexture.reset();
        m_fireLightmapTexture.reset();
        m_lightProbes.reset();
        m_isLevelSunShadowStale = true;
        Core::StepTimes steps;
        CreateReflectionProbes();
        steps.Finish("reflection probes");
        // The bytes of the map are kept: a bake signs its lightmap with them and with the sun it was baked with.
        LevelFiles read = files.get();
        steps.Finish("waiting for the files");
        m_mapFileBytes = read.map.has_value() ? std::move(*read.map) : std::vector<std::byte>{};

        const std::uint64_t signature = Baking::CalculateLightmapSignature(m_mapFileBytes, m_level.GetSun());
        std::optional<Baking::LoadedLightmap> loaded;
        if (read.lightmap.has_value())
            loaded = Baking::LoadLightmap(*read.lightmap, m_level.GetLightmapAtlas(), signature);
        steps.Finish("file");
        report(0.1f);
        if (!loaded.has_value())
        {
            Core::Log::Write(LogCategory::World, LogLevel::Info,
                             "No lightmap baked for {} as it is now: lit without baked shadows", m_levelPath);
            return;
        }
        m_lightmapTexture = Renderer::GLTexture::CreateLightmap(loaded->texels, World::LightmapAtlasSize);
        m_fireLightmapTexture = Renderer::GLTexture::CreateFireLightmap(loaded->fireTexels, World::LightmapAtlasSize);
        steps.Finish("textures");
        report(0.32f);
        m_lightProbes = CreateLightProbeVolume(loaded->probes, loaded->coarseProbes, m_level.GetSun(),
                                               m_level.GetShotBrushes().brushes);
        steps.Finish("light probes and the light of the fog");
        report(1.0f);
        Core::Log::Write(LogCategory::World, LogLevel::Info, "Lightmap of {} loaded: {}", m_levelPath, steps.GetText());
    }

    void Application::CreateReflectionProbes()
    {
        m_reflectionProbes.reset();
        m_areReflectionsStale = true;
        const std::vector<Renderer::ReflectionProbePlacement>& placements = m_level.GetReflectionProbes();
        if (placements.empty())
            return;
        std::expected<Renderer::ReflectionProbes, std::string> probes =
            Renderer::ReflectionProbes::Create(m_assetsDirectory / "Shaders" / "ReflectionFilter.comp", placements);
        if (!probes.has_value())
        {
            Core::Log::Write(LogCategory::Renderer, LogLevel::Error, "Reflection probes not created: {}", probes.error());
            return;
        }
        m_reflectionProbes = std::move(*probes);
    }

    const Renderer::ReflectionProbes* Application::UpdateReflectionProbes(const Renderer::SceneLighting& frameLighting,
                                                                          bool hasClouds, float interpolationFactor)
    {
        if (!m_reflectionProbes.has_value() || !m_renderSettings.reflections.isEnabled)
            return nullptr;

        // Stale: wait for the clouds (made by a thread, their first map whole at once), then see the world from every probe.
        constexpr int CloudFillFrames = 20;
        if (std::exchange(m_areReflectionsStale, false))
            m_reflectionCaptureDelay = hasClouds ? CloudFillFrames : 1;
        if (m_reflectionCaptureDelay > 0 && --m_reflectionCaptureDelay == 0)
        {
            Renderer::GLDebugGroup group("Reflection probes");
            const auto start = std::chrono::steady_clock::now();

            // The level as it always looks: the final picture of the materials (whatever the debug views show), without
            // the lamps (their light is in the lightmap) and the dogs, the fires at their steady light.
            Renderer::RenderSettings settings = m_renderSettings;
            settings.isWireframeEnabled = false;
            settings.shadingView = Renderer::ShadingView::Final;
            settings.skippedLitParts = 0;
            const auto drawWorld = [&](const Renderer::View& faceView)
            {
                Renderer::SceneLighting lighting =
                    Renderer::CalculateSceneLighting(faceView, settings, m_level.GetSun(), m_level.GetFog());
                lighting.windTime = frameLighting.windTime;
                lighting.lightmap = frameLighting.lightmap;
                lighting.fireLightmap = frameLighting.fireLightmap;
                lighting.probes = frameLighting.probes;
                Renderer::DrawMeshes(m_registry, faceView, interpolationFactor, m_renderAssets, m_systemShaders, settings,
                                     lighting, m_skinningBuffer, {.drawsMovingModels = false});
                Renderer::DrawSky(m_registry, faceView, m_renderAssets, m_systemShaders, settings,
                                  hasClouds ? &*m_clouds : nullptr, m_level.GetSun(), lighting.fog);
            };
            m_reflectionProbes->Capture(drawWorld, Renderer::ConvertSRGBToLinear(BackgroundColor));

            const std::chrono::duration<double, std::milli> time = std::chrono::steady_clock::now() - start;
            Core::Log::Write(LogCategory::Renderer, LogLevel::Info, "Reflection probes: {} captured in {:.0f} ms, {:.1f} MB",
                             m_reflectionProbes->GetCount(), time.count(),
                             static_cast<double>(m_reflectionProbes->GetVideoMemorySize()) / (1024.0 * 1024.0));
        }
        return m_reflectionProbes->IsCaptured() ? &*m_reflectionProbes : nullptr;
    }

    void Application::CopyPlayerPlace()
    {
        // The other way than --start (see Initialize): the center of the box back into map units (x, y, z) <- game
        // (x, -z, y), down to the origin of the entity; the yaw (radians counter-clockwise from -z, the map angle 90) back
        // into the map angle; the pitch into degrees.
        // In the free-fly camera its place is copied: a player standing there would have their eyes where the camera is,
        // so the center of their box is PlayerEyeHeight lower.
        const bool isFlying = m_gameplay.controlMode == Gameplay::ControlMode::FreeFlyCamera;
        const entt::entity viewer = isFlying ? m_gameplay.freeFlyCamera : m_gameplay.player;
        glm::vec3 center = m_registry.get<Core::Transform>(viewer).position;
        if (isFlying)
            center.y -= Gameplay::PlayerEyeHeight;
        const Gameplay::LookAngles& look = m_registry.get<Gameplay::LookAngles>(viewer);
        const double x = Core::MetersToMapUnits(static_cast<double>(center.x));
        const double y = Core::MetersToMapUnits(-static_cast<double>(center.z));
        const double z = Core::MetersToMapUnits(static_cast<double>(center.y)) - World::PlayerBoxCenterAboveOrigin -
                         World::StartAboveFloor;
        const double angle = 90.0 + glm::degrees(static_cast<double>(look.yaw));
        const std::string place = std::format("{:.0f},{:.0f},{:.0f},{:.0f},{:.0f}", x, y, z,
                                              angle - 360.0 * std::floor(angle / 360.0),
                                              glm::degrees(static_cast<double>(look.pitch)));
        Platform::CopyToClipboard(place);
        Core::Log::Write(LogCategory::Gameplay, LogLevel::Info, "Place (--start, copied): {}", place);
    }

    const Renderer::PlanarReflection* Application::DrawWaterReflection(const Renderer::View& view,
                                                                       const Renderer::SceneLighting& frameLighting,
                                                                       bool hasClouds, float interpolationFactor,
                                                                       int sceneWidth, int sceneHeight)
    {
        PROFILE_ZONE();
        if (!m_renderSettings.reflections.isPlanarEnabled || !m_waterRenderer.ShouldDrawReflection(m_registry, view))
            return nullptr;
        const auto surfaces = m_registry.view<const Renderer::WaterSurface>();
        if (surfaces.begin() == surfaces.end())
            return nullptr;
        const float waterHeight = surfaces.get<const Renderer::WaterSurface>(*surfaces.begin()).height;
        if (view.position.y <= waterHeight)
            return nullptr;

        Renderer::GLDebugGroup group("Water reflection");
        PROFILE_GPU_ZONE("Water reflection");

        // A third of the width and height of the scene (a ninth of its pixels): the ripples blur the reflection anyway.
        // Measured on the Intel laptop at the south shore: half of each (a quarter of the pixels) cost 4.1 ms, a third
        // with the parallax and the probes off and a reach of 50 m 2.6 ms, and looked the same.
        const int width = std::max(sceneWidth / 3, 1);
        const int height = std::max(sceneHeight / 3, 1);
        m_waterReflection.Begin(width, height, Renderer::ConvertSRGBToLinear(BackgroundColor));

        // The light as seen from the mirrored eyes (the directions of the camera are mirrored too), the baked light of
        // the frame, no light of the screen (the fog volume, the ambient occlusion: pictures of the eyes, not of the
        // mirror). The fog rises with the height of the eyes: the real eyes, not the mirrored ones under the water.
        const Renderer::View mirrored = Renderer::MirrorView(view, waterHeight);
        Renderer::SceneLighting lighting =
            Renderer::CalculateSceneLighting(mirrored, m_renderSettings, m_level.GetSun(), m_level.GetFog());
        lighting.cameraHeight = frameLighting.cameraHeight;
        lighting.windTime = frameLighting.windTime;
        lighting.lightmap = frameLighting.lightmap;
        lighting.fireLightmap = frameLighting.fireLightmap;
        lighting.fireCount = frameLighting.fireCount;
        lighting.probes = frameLighting.probes;
        lighting.inverseScreenSize = 1.0f / glm::vec2(static_cast<float>(width), static_cast<float>(height));

        // What the ripples blur away anyway is left out: the reflections of the probes on metal and puddles, and the
        // parallax of the stones (each pixel of it walks the height map in steps).
        Renderer::RenderSettings settings = m_renderSettings;
        settings.isParallaxEnabled = false;
        // Keeps what is over the water (a few centimeters under it too, so no gap opens at the shoreline).
        lighting.clipPlane = glm::vec4(0.0f, 1.0f, 0.0f, -(waterHeight - 0.05f));

        // The mirrored world turns its faces inside out: their front is clockwise now. The grass is too small to show in
        // the reflection, what is farther than ReflectionReach is lost in the fog (80 m cost 0.8 ms more, unseen). The
        // distances are measured from the mirrored eyes, as far under the water as the eyes are over it: a house
        // ReflectionReach meters away across the water is up to twice that height farther from them, so the limit grows
        // with it (a fixed one emptied the reflection when the eyes rose high).
        constexpr float ReflectionReach = 50.0f;
        const float reflectionDistance = ReflectionReach + 2.0f * (view.position.y - waterHeight);
        glFrontFace(GL_CW);
        glEnable(GL_CLIP_DISTANCE0);
        m_renderStatistics += Renderer::DrawMeshes(
            m_registry, mirrored, interpolationFactor, m_renderAssets, m_systemShaders, settings, lighting,
            m_skinningBuffer, {.drawsSwayingMeshes = false, .maximumDistance = reflectionDistance});
        glDisable(GL_CLIP_DISTANCE0);
        m_renderStatistics += Renderer::DrawSky(m_registry, mirrored, m_renderAssets, m_systemShaders, m_renderSettings,
                                                hasClouds ? &*m_clouds : nullptr, m_level.GetSun(), lighting.fog);
        glFrontFace(GL_CCW);
        return &m_waterReflection;
    }

    void Application::DrawCreatureReflections(const Renderer::View& view, Renderer::SceneLighting& lighting,
                                              float interpolationFactor, int sceneWidth, int sceneHeight)
    {
        PROFILE_ZONE();
        m_mirroredCreatures.clear();
        const std::vector<Renderer::PuddleMirror>& puddles = m_level.GetPuddles();
        if (!m_renderSettings.reflections.isEnabled || !m_renderSettings.reflections.isScreenSpaceEnabled || puddles.empty())
            return;

        // Which creature is seen in which puddle: those near enough to matter, in a puddle in view, and with nothing of the
        // level between the puddle and them (a dog behind a wall). The nearest first, for the shader knows only so many.
        constexpr float Reach = 30.0f;
        struct Mirrored
        {
            entt::entity entity = entt::null;
            std::size_t puddle = 0;
            glm::vec4 sphere{0.0f};
            float distance = 0.0f;
        };
        std::vector<Mirrored> creatures;
        const Renderer::Frustum frustum = Renderer::CalculateFrustum(view.projectionMatrix * view.viewMatrix);
        for (const auto [entity, transform, body, pose] :
             m_registry.view<const Core::Transform, const Physics::CharacterBody, const Renderer::ModelPose>().each())
        {
            const glm::vec3& center = transform.position;
            const float distance = glm::distance(view.position, center);
            const float radius = glm::length(glm::vec3(body.halfExtents));
            if (distance > Reach)
                continue;
            const std::optional<std::size_t> puddle =
                Renderer::FindPuddleReflecting(puddles, view.position, center, radius);
            if (!puddle.has_value() ||
                !Renderer::IsSphereInFrustum(frustum, puddles[*puddle].center, puddles[*puddle].radius))
                continue;
            const World::TraceResult way = World::TraceBox(
                m_level.GetShotBrushes(), glm::dvec3(puddles[*puddle].center + puddles[*puddle].normal * 0.1f),
                glm::dvec3(center), glm::dvec3(0.0));
            if (way.fraction < 1.0)
                continue;
            creatures.push_back({.entity = entity,
                                 .puddle = *puddle,
                                 .sphere = glm::vec4(glm::vec3(view.viewMatrix * glm::vec4(center, 1.0f)), radius),
                                 .distance = distance});
        }
        if (creatures.empty())
            return;
        std::ranges::sort(creatures, {}, &Mirrored::distance);
        if (creatures.size() > Renderer::MaximumMirroredCreatures)
            creatures.resize(Renderer::MaximumMirroredCreatures);

        Renderer::GLDebugGroup group("Creatures in puddles");
        PROFILE_GPU_ZONE("Creatures in puddles");
        m_creatureReflection.Begin(sceneWidth, sceneHeight, glm::vec4(0.0f));
        Renderer::RenderSettings settings = m_renderSettings;
        settings.isParallaxEnabled = false;

        // Each mirrored in the plane of its own puddle. The faces are inside out, and what is under the puddle is cut away
        // (see DrawWaterReflection); lit by the baked light and the sun, with the fog of the whole way.
        glFrontFace(GL_CW);
        glEnable(GL_CLIP_DISTANCE0);
        for (const Mirrored& creature : creatures)
        {
            const Renderer::PuddleMirror& puddle = puddles[creature.puddle];
            const Renderer::View mirrored = Renderer::MirrorView(view, puddle.center, puddle.normal);
            Renderer::SceneLighting mirroredLighting =
                Renderer::CalculateSceneLighting(mirrored, m_renderSettings, m_level.GetSun(), m_level.GetFog());
            mirroredLighting.cameraHeight = lighting.cameraHeight;
            mirroredLighting.probes = lighting.probes;
            mirroredLighting.levelSunShadow = lighting.levelSunShadow;
            if (lighting.levelSunShadow != nullptr)
                mirroredLighting.viewToLevelSun =
                    lighting.levelSunShadow->GetWorldToTexture() * glm::inverse(mirrored.viewMatrix);
            mirroredLighting.mipBias = lighting.mipBias;
            mirroredLighting.inverseScreenSize =
                1.0f / glm::vec2(static_cast<float>(sceneWidth), static_cast<float>(sceneHeight));
            mirroredLighting.clipPlane = glm::vec4(puddle.normal, -glm::dot(puddle.normal, puddle.center) + 0.02f);

            m_renderStatistics += Renderer::DrawMeshes(m_registry, mirrored, interpolationFactor, m_renderAssets,
                                                       m_systemShaders, settings, mirroredLighting, m_skinningBuffer,
                                                       {.onlyModels = std::span(&creature.entity, 1)});
            m_mirroredCreatures.push_back(creature.sphere);
        }
        glDisable(GL_CLIP_DISTANCE0);
        glFrontFace(GL_CCW);

        lighting.creatureReflection = &m_creatureReflection;
        lighting.mirroredCreatures = m_mirroredCreatures;
    }

    void Application::UpdateLightmapBake()
    {
        if (std::exchange(m_lightmapControls.isCancelRequested, false))
        {
            m_lightmapBake.Cancel();
            Core::Log::Write(LogCategory::World, LogLevel::Info, "Lightmap bake cancelled");
        }
        if (std::exchange(m_lightmapControls.isBakeRequested, false) && !m_lightmapBake.IsRunning())
        {
            m_lightmapSignature = Baking::CalculateLightmapSignature(m_mapFileBytes, m_level.GetSun());
            const bool isDraft = m_lightmapControls.isDraft;
            m_lightmapBake.Start(CollectBakeScene(),
                                 Baking::GetBakeSettings(isDraft ? Baking::BakeQuality::Draft : Baking::BakeQuality::Final));
            Core::Log::Write(LogCategory::World, LogLevel::Info, "Lightmap bake of {} started ({})", m_levelPath,
                             isDraft ? "draft" : "final");
        }

        // A finished bake: packed into the format of the texture, saved next to the map and shown at once. It belongs to the
        // atlas of the level as it is: a reload cancels the bake (see ReloadLevel).
        const float seconds = m_lightmapBake.GetElapsedSeconds();
        if (std::optional<Baking::BakeResult> baked = m_lightmapBake.TakeResult(); baked.has_value())
        {
            const std::vector<std::uint32_t> texels = Baking::PackLightmap(m_level.GetLightmapAtlas(), baked->faces);
            const std::vector<std::uint32_t> fireTexels =
                Baking::PackFireLightmap(m_level.GetLightmapAtlas(), baked->fires);
            for (const std::filesystem::path& folder : GetSaveFolders())
            {
                const std::filesystem::path path = Baking::GetLightmapPath(folder / m_levelPath);
                const std::expected<void, std::string> saved = Baking::SaveLightmap(
                    path, m_level.GetLightmapAtlas(), texels, baked->probes, baked->coarseProbes, fireTexels,
                    m_lightmapSignature);
                if (!saved.has_value())
                    Core::Log::Write(LogCategory::World, LogLevel::Error, "Lightmap not saved: {}", saved.error());
            }
            m_lightmapTexture = Renderer::GLTexture::CreateLightmap(texels, World::LightmapAtlasSize);
            m_fireLightmapTexture = Renderer::GLTexture::CreateFireLightmap(fireTexels, World::LightmapAtlasSize);
            m_lightProbes = CreateLightProbeVolume(baked->probes, baked->coarseProbes, m_level.GetSun(),
                                                   m_level.GetShotBrushes().brushes);
            m_isLevelSunShadowStale = true;
            m_areReflectionsStale = true;
            Core::Log::Write(LogCategory::World, LogLevel::Info, "Lightmap of {} baked in {:.1f} s", m_levelPath, seconds);

            // Started with --bake: the work is done.
            if (m_isBakeRun)
                m_window.RequestClose();
        }

        m_lightmapControls.isLoaded = m_lightmapTexture.has_value();
        m_lightmapControls.isBaking = m_lightmapBake.IsRunning();
        m_lightmapControls.progress = m_lightmapBake.GetProgress();
        m_lightmapControls.elapsedSeconds = m_lightmapBake.GetElapsedSeconds();
    }

    std::vector<std::filesystem::path> Application::GetSaveFolders() const
    {
        // The assets the game reads, and the repository when a Release build (which reads its own copy of the assets) runs
        // on the computer it was built on.
        std::vector<std::filesystem::path> folders = {m_assetsDirectory};
        std::error_code error;
        if (!m_projectAssetsDirectory.empty() &&
            !std::filesystem::equivalent(m_projectAssetsDirectory, m_assetsDirectory, error))
            folders.push_back(m_projectAssetsDirectory);
        return folders;
    }

    void Application::LoadSettings()
    {
        // The graphics settings saved last; without the file the defaults of RenderSettings stay.
        Core::SettingsFile graphics;
        Renderer::BindRenderSettings(graphics, m_renderSettings);
        ReadSettingsFile(graphics, GraphicsSettingsPath, false);

        LoadColorGrade();

        // The tuning of the player, the enemies and the world.
        Core::SettingsFile player;
        Gameplay::BindPlayerSettings(player, m_gameplay, m_registry);
        ReadSettingsFile(player, PlayerSettingsPath, false);
        Core::SettingsFile enemies;
        Gameplay::BindEnemySettings(enemies, m_gameplay);
        ReadSettingsFile(enemies, EnemySettingsPath, false);
        Core::SettingsFile world;
        Gameplay::BindWorldSettings(world, m_gameplay);
        ReadSettingsFile(world, WorldSettingsPath, false);
    }

    const World::Episode* Application::FindEpisode(std::string_view levelPath) const
    {
        for (const World::Episode& episode : m_episodes)
            if (std::ranges::contains(episode.levelPaths, levelPath))
                return &episode;
        return nullptr;
    }

    void Application::LoadColorGrade()
    {
        // Neutral first: a level of an episode without a grade (the test rooms) shows the colors as the tone mapping
        // leaves them, whatever the episode before had.
        m_renderSettings.colorGrade.grade = Renderer::ColorGrade();
        // The scene of the menu is a part of the start map and looks like it.
        const World::Episode* episode = FindEpisode(m_levelPath == MenuMapPath ? StartMapPath : m_levelPath);
        if (episode == nullptr || episode->colorGradePath.empty())
            return;

        Core::SettingsFile file;
        Renderer::BindColorGrade(file, m_renderSettings.colorGrade.grade);
        ReadSettingsFile(file, episode->colorGradePath, true);
    }

    void Application::ChangeLevel(const std::string& levelPath, const std::function<void(float)>& reportProgress)
    {
        // Back to the old path if the new map cannot be read: the old level stays, and so does its grade.
        const std::string oldLevelPath = std::exchange(m_levelPath, levelPath);
        if (!ReloadLevel(reportProgress))
        {
            m_levelPath = oldLevelPath;
            return;
        }

        Gameplay::RespawnPlayer(m_gameplay, m_registry, m_level.GetPlayerStart());
        LoadColorGrade();
        // Another level chosen in the Levels menu while in one (else the player gets to it as its screen begins).
        if (IsInLevel())
            Gameplay::ReachStoryLevel(m_gameplay.letters, FindStoryLevel(m_levelPath));
        Core::Log::Write(LogCategory::World, LogLevel::Info, "Level {} loaded", m_levelPath);
    }

    void Application::LoadGameOptions()
    {
        // A file of the player that is missing (the first start) or not read leaves the options of the code.
        // The graphics start as the video card can bear (see GetDefaultGraphicsOptions).
        const std::filesystem::path path = Platform::GetUserDataDirectory() / GameOptionsFileName;
        const UI::GraphicsOptions defaultGraphics = UI::GetDefaultGraphicsOptions(m_renderSettings.isIntegratedGPU);
        m_gameUI.SetMenuDefaultGraphics(defaultGraphics);
        UI::GameOptions options;
        options.graphics = defaultGraphics;
        if (std::filesystem::exists(path))
        {
            Core::SettingsFile file;
            UI::BindGameOptions(file, options);
            const std::expected<std::string, std::string> text = Core::ReadTextFile(path);
            const std::expected<void, std::string> read =
                text.has_value() ? file.Read(*text) : std::expected<void, std::string>(std::unexpected(text.error()));
            if (!read.has_value())
                Core::Log::Write(LogCategory::Core, LogLevel::Error, "Options not read ({}): {}", path.string(),
                                 read.error());
        }
        ApplyGameOptions(options);
        // The menu starts from them as saved.
        m_gameUI.SetMenuOptions(m_options);
    }

    void Application::ApplyGameOptions(const UI::GameOptions& options)
    {
        const UI::DisplayOptions& display = options.display;
        const UI::DisplayOptions old = m_options.display;
        const bool isFirst = !m_areOptionsApplied;
        m_areOptionsApplied = true;
        m_options = options;

        // The window only when its mode or size changed: changing it blinks the screen.
        const Platform::DisplayResolutions resolutions = m_window.GetDisplayResolutions();
        const Platform::WindowSize size = UI::GetResolutionInUse(display, resolutions);
        if (isFirst || display.windowMode != old.windowMode || size != UI::GetResolutionInUse(old, resolutions))
            m_window.SetScreenMode(display.windowMode, size);
        if (isFirst || display.vSync != old.vSync)
            m_window.SetVSyncMode(display.vSync);
        m_frameLimiter.SetMaxFPS(UI::IsFPSLimitUsed(display) ? display.fpsLimit : 0);
        m_renderSettings.brightnessStops = UI::GetBrightnessStops(display.brightness);
        UI::ApplyGraphicsOptions(options.graphics, m_renderSettings);
        UI::ApplyAudioOptions(options.audio, m_audio);
        UI::ApplyKeyBindings(options.controls.keys, m_inputBindings);
        ApplyGamepadOptions(options.controls.gamepad);
        ApplyGameplayOptions(options.gameplay);
        ApplyFieldOfView();
        if (!display.isFPSShown)
            m_gameUI.SetFPSCounter(std::nullopt);

        // The menu offers the resolutions the monitor has.
        m_gameUI.SetDisplayResolutions(resolutions);
    }

    void Application::ApplyGameplayOptions(const UI::GameplayOptions& options)
    {
        m_gameplay.isScreenShakeEnabled = options.isScreenShakeEnabled;
        m_gameplay.isLandingDipEnabled = options.isLandingDipEnabled;
        m_gameplay.arePickupOutlinesEnabled = options.arePickupOutlinesShown;
        if (m_registry.valid(m_gameplay.player))
            if (auto* weaponViewModel = m_registry.try_get<Gameplay::WeaponViewModel>(m_gameplay.player))
                weaponViewModel->isSwayEnabled = options.isWeaponSwayEnabled;
        m_gameUI.SetGameplayOptions(options);
    }

    void Application::ApplyGamepadOptions(const UI::GamepadOptions& options)
    {
        // The sensitivity and INVERT Y shape every turn of the stick, the vibration every level of the motors (see
        // ShapeStickTurn and UpdateGamepadVibration).
        m_inputDevices.gamepad.SetDeadZone(UI::GetStickDeadZone(options.deadZone));
        m_inputDevices.gamepad.SetSticksSwapped(options.areSticksSwapped);
        m_gameplay.aimAssist.settings.isEnabled = options.isAimAssistEnabled;
    }

    void Application::TakeBindingInput()
    {
        const Input::Keyboard& keyboard = m_inputDevices.keyboard;
        if (keyboard.WasKeyPressed(Input::Key::Escape) ||
            m_inputDevices.gamepad.WasButtonPressed(Input::GamepadButton::East))
        {
            m_gameUI.CancelBindingInMenu();
            return;
        }
        // The buttons of the mouse, then the keys (by their places, see Input::Key), the first pressed this frame.
        for (int button = 1; button <= 5; ++button)
            if (m_inputDevices.mouse.WasButtonPressed(static_cast<Input::MouseButton>(button)))
            {
                m_gameUI.BindInMenu(static_cast<Input::MouseButton>(button));
                return;
            }
        for (std::size_t key = 1; key < Input::KeyCount; ++key)
            if (keyboard.WasKeyPressed(static_cast<Input::Key>(key)))
            {
                m_gameUI.BindInMenu(static_cast<Input::Key>(key));
                return;
            }
    }

    glm::vec2 Application::ShapeMouseMovement(glm::vec2 movement)
    {
        // Smoothing: the movement of this frame and of the one before, averaged; a jerk of one frame is spread over two.
        const UI::MouseOptions& mouse = m_options.controls.mouse;
        const glm::vec2 previous = std::exchange(m_previousMouseMovement, movement);
        glm::vec2 shaped = mouse.isSmoothed ? (movement + previous) * 0.5f : movement;
        // Inverted: the mouse pushed forward (up the screen, -y) looks down.
        if (mouse.isYInverted)
            shaped.y = -shaped.y;
        return shaped * UI::GetSensitivityScale(mouse.sensitivity);
    }

    glm::vec2 Application::ShapeStickTurn(glm::vec2 turn) const
    {
        const UI::GamepadOptions& gamepad = m_options.controls.gamepad;
        if (gamepad.isYInverted)
            turn.y = -turn.y;
        return turn * UI::GetSensitivityScale(gamepad.sensitivity);
    }

    void Application::ApplyFieldOfView()
    {
        // The player's eyes (the player is made once, before the options are first applied).
        if (Renderer::CameraLens* lens = m_registry.try_get<Renderer::CameraLens>(m_gameplay.player))
            lens->verticalFOV = UI::CalculateVerticalFOV(m_options.graphics.fieldOfView);
    }

    void Application::SaveGameOptions() const
    {
        UI::GameOptions options = m_options;
        Core::SettingsFile file;
        UI::BindGameOptions(file, options);
        const std::filesystem::path path = Platform::GetUserDataDirectory() / GameOptionsFileName;
        if (const std::expected<void, std::string> written = Core::WriteTextFile(path, file.Write(GameOptionsComment));
            !written.has_value())
            Core::Log::Write(LogCategory::Core, LogLevel::Error, "Options not saved: {}", written.error());
    }

    void Application::UpdateOptions()
    {
        // Changed from the pause menu, the level behind it is drawn again, with the new options, and kept anew.
        if (const std::optional<UI::GameOptions> changed = m_gameUI.TakeChangedOptions())
        {
            ApplyGameOptions(*changed);
            m_pauseBackdrop.Forget();
        }
        if (m_gameUI.TakeOptionsToSave())
            SaveGameOptions();
    }

    void Application::UpdateFPSCounter()
    {
        // Every whole second the frames counted in it are shown, so the number stays still enough to read.
        if (!m_options.display.isFPSShown)
            return;
        ++m_countedFrames;
        m_countedTime += m_frameDeltaTime;
        if (m_countedTime < 1.0f)
            return;
        m_gameUI.SetFPSCounter(static_cast<int>(std::lround(static_cast<float>(m_countedFrames) / m_countedTime)));
        m_countedFrames = 0;
        m_countedTime = 0.0f;
    }

    void Application::ReadSettingsFile(const Core::SettingsFile& file, const std::string& path, bool isRequired) const
    {
        const std::filesystem::path fullPath = m_assetsDirectory / path;
        if (!isRequired && !std::filesystem::exists(fullPath))
        {
            Core::Log::Write(LogCategory::Core, LogLevel::Info, "No {}: the defaults are used", path);
            return;
        }

        const std::expected<std::string, std::string> text = Core::ReadTextFile(fullPath);
        if (!text.has_value())
        {
            Core::Log::Write(LogCategory::Core, LogLevel::Error, "{} not read: {}", path, text.error());
            return;
        }
        if (const std::expected<void, std::string> read = file.Read(*text); !read.has_value())
            Core::Log::Write(LogCategory::Core, LogLevel::Error, "{}, {}", path, read.error());
    }

    void Application::SaveSettingsFile(const Core::SettingsFile& file, const std::string& path) const
    {
        // The comment at the top of the file the game reads is kept (what the file is, who approved the grade).
        const std::expected<std::string, std::string> oldText = Core::ReadTextFile(m_assetsDirectory / path);
        SaveTextFile(file.Write(oldText.has_value() ? std::string_view(*oldText) : SettingsFileComment), path);
    }

    void Application::SaveTextFile(const std::string& text, const std::string& path) const
    {
        for (const std::filesystem::path& folder : GetSaveFolders())
        {
            if (const std::expected<void, std::string> written = Core::WriteTextFile(folder / path, text);
                !written.has_value())
                Core::Log::Write(LogCategory::Core, LogLevel::Error, "Not saved: {}", written.error());
            else
                Core::Log::Write(LogCategory::Core, LogLevel::Info, "Saved {}", Core::ToUTF8String(folder / path));
        }
    }

    void Application::LoadSoundTuning()
    {
        const std::filesystem::path fullPath = m_assetsDirectory / SoundTuningPath;
        if (!std::filesystem::exists(fullPath))
            return;
        const std::expected<std::string, std::string> text = Core::ReadTextFile(fullPath);
        if (!text.has_value())
        {
            Core::Log::Write(LogCategory::Audio, LogLevel::Error, "{} not read: {}", SoundTuningPath, text.error());
            return;
        }
        std::expected<Audio::SoundTuning, std::string> tuning = Audio::ParseSoundTuning(*text);
        if (!tuning.has_value())
        {
            Core::Log::Write(LogCategory::Audio, LogLevel::Error, "{}, {}", SoundTuningPath, tuning.error());
            return;
        }
        m_audio.SetTuning(std::move(*tuning));
    }

    void Application::UpdateGamepadVibration()
    {
        // Only a gamepad in the hands vibrates, not one lying on the table while the mouse plays. In the menus only their own
        // ticks are felt: what was going on in the game goes on after the pause. The Try buttons of the debug overlay are
        // always felt.
        Gameplay::Vibration& vibration = m_gameplay.vibration;
        const bool isGamePaused = (!IsInLevel() || m_isPaused) && !vibration.isTried;
        const bool isFelt = m_inputDevices.deviceInUse == Input::DeviceInUse::Gamepad || vibration.isTried;
        Gameplay::VibrationLevels levels = Gameplay::UpdateVibration(vibration, m_frameDeltaTime, isGamePaused);
        if (!isFelt)
            levels = {};
        const float strength = UI::GetVibrationScale(m_options.controls.gamepad.vibration);
        m_window.SetGamepadVibration(levels.heavy * strength, levels.light * strength);
    }

    void Application::SaveRequestedSettings()
    {
        if (std::exchange(m_saveRequests.sounds, false))
        {
            const std::expected<std::string, std::string> oldText = Core::ReadTextFile(m_assetsDirectory / SoundTuningPath);
            SaveTextFile(Audio::FormatSoundTuning(m_audio.GetTuning(),
                                                  oldText.has_value() ? std::string_view(*oldText) : SoundTuningComment),
                         SoundTuningPath);
        }

        if (std::exchange(m_saveRequests.graphics, false))
        {
            Core::SettingsFile file;
            Renderer::BindRenderSettings(file, m_renderSettings);
            SaveSettingsFile(file, GraphicsSettingsPath);
        }

        if (std::exchange(m_saveRequests.colorGrade, false))
        {
            const World::Episode* episode = FindEpisode(m_levelPath);
            if (episode == nullptr || episode->colorGradePath.empty())
                Core::Log::Write(LogCategory::Renderer, LogLevel::Warning,
                                 "Grade not saved: the episode of {} has no grade file", m_levelPath);
            else
            {
                Core::SettingsFile file;
                Renderer::BindColorGrade(file, m_renderSettings.colorGrade.grade);
                SaveSettingsFile(file, episode->colorGradePath);
            }
        }

        if (std::exchange(m_saveRequests.player, false))
        {
            Core::SettingsFile file;
            Gameplay::BindPlayerSettings(file, m_gameplay, m_registry);
            SaveSettingsFile(file, PlayerSettingsPath);
        }

        if (std::exchange(m_saveRequests.enemies, false))
        {
            Core::SettingsFile file;
            Gameplay::BindEnemySettings(file, m_gameplay);
            SaveSettingsFile(file, EnemySettingsPath);
        }

        if (std::exchange(m_saveRequests.world, false))
        {
            Core::SettingsFile file;
            Gameplay::BindWorldSettings(file, m_gameplay);
            SaveSettingsFile(file, WorldSettingsPath);
        }
    }

    Baking::BakeScene Application::CollectBakeScene() const
    {
        Baking::BakeScene scene{
            .atlas = m_level.GetLightmapAtlas(),
            .skyPolygons = m_level.GetSkyPolygons(),
            .sun = m_level.GetSun(),
            .fineProbeArea = m_level.GetProbeArea(),
        };

        // How much every face reflects: the average color of its texture, for the bounce. Every texture is read once. A
        // face of stained glass also lets light through, in the hue of the same color. A face with holes cut out of its
        // picture (a flat tree of the backdrop town: bare branches on nothing) lets through as much as is cut out: a ray
        // crosses both faces of such a thin box, so each lets through the square root of it. Without that a flat tree
        // threw a shadow as solid as a wall, a square of 8 m.
        std::unordered_map<std::string, TextureLight> textureLights;
        for (const World::LightmapFace& face : scene.atlas.faces)
        {
            auto [place, isNew] = textureLights.try_emplace(face.textureName);
            if (isNew)
                place->second = CalculateTextureLight(m_assetsDirectory / ("Textures/" + face.textureName + ".png"));
            scene.faceAlbedos.push_back(place->second.albedo);
            const bool isGlass = Renderer::IsStainedGlass(face.textureName);
            scene.faceTransmittances.push_back(isGlass ? CalculateGlassTransmittance(place->second.albedo)
                                                       : glm::vec3(std::sqrt(place->second.openPart)));
        }

        // Every static light where it stands. A fire is baked at its steady light: its flicker moves it and changes its
        // intensity every frame, around these values (see Renderer::Flicker). It carries its number among the fires of
        // the level, the number the faces it lights know it by (see World::LightmapFace::fires).
        const std::vector<entt::entity>& fireLights = m_level.GetFireLights();
        const auto lights = m_registry.view<const Core::Transform, const Renderer::Light>();
        lights.each([&](entt::entity entity, const Core::Transform& transform, const Renderer::Light& light)
        {
            if (!light.isStatic)
                return;
            Baking::BakeLight bakeLight{
                .position = transform.position,
                .direction = transform.rotation * Core::LocalForward,
                .light = light,
            };
            if (const Renderer::Flicker* flicker = m_registry.try_get<Renderer::Flicker>(entity); flicker != nullptr)
            {
                bakeLight.position = flicker->basePosition;
                bakeLight.light.intensity = flicker->baseIntensity;
            }
            if (const auto fire = std::ranges::find(fireLights, entity); fire != fireLights.end())
                bakeLight.fire = static_cast<int>(fire - fireLights.begin());
            scene.lights.push_back(bakeLight);
        });

        // What casts shadows without a lightmap (see Baking::BakeScene::shadowCasters): the grass, and the models standing
        // in the level, every triangle of every part moved where the model stands. Their files are read again here: the
        // model store keeps only what the video card draws. A model is read once however many times it stands.
        const std::vector<glm::vec3>& grass = m_level.GetGrassShadowCasters();
        for (std::size_t corner = 0; corner + 2 < grass.size(); corner += 3)
            scene.shadowCasters.push_back(Baking::Triangle{.a = grass[corner], .b = grass[corner + 1], .c = grass[corner + 2]});
        std::unordered_map<std::string, std::optional<Renderer::ModelData>> models;
        for (const World::Level::PlacedModel& placed : m_level.GetPlacedModels())
        {
            auto [place, isNew] = models.try_emplace(placed.modelPath);
            if (isNew)
            {
                std::expected<Renderer::ModelData, std::string> loaded =
                    Renderer::LoadGLTFFile(m_assetsDirectory / placed.modelPath);
                if (loaded.has_value())
                    place->second = std::move(*loaded);
                else
                    Core::Log::Write(LogCategory::World, LogLevel::Warning, "{} casts no shadow in the bake: {}",
                                     placed.modelPath, loaded.error());
            }
            if (!place->second.has_value())
                continue;
            const glm::mat4 entityMatrix = Core::CalculateModelMatrix(placed.transform);
            for (const Renderer::ModelPartData& part : place->second->parts)
            {
                const glm::mat4 matrix = entityMatrix * part.transform;
                const auto at = [&](std::uint32_t index)
                { return glm::vec3(matrix * glm::vec4(part.mesh.vertices[index].position, 1.0f)); };
                const std::vector<std::uint32_t>& indices = part.mesh.indices;
                for (std::size_t corner = 0; corner + 2 < indices.size(); corner += 3)
                    scene.shadowCasters.push_back(Baking::Triangle{
                        .a = at(indices[corner]), .b = at(indices[corner + 1]), .c = at(indices[corner + 2])});
            }
        }
        Core::Log::Write(LogCategory::World, LogLevel::Info, "Bake: {} triangles of grass and models cast shadows",
                         scene.shadowCasters.size());
        return scene;
    }

    void Application::DrawScene(int widthInPixels, int heightInPixels, float deltaTime)
    {
        PROFILE_ZONE();

        m_renderAssets.textures.SetSmoothed(m_renderSettings.areTexturesSmoothed);

        const float interpolationFactor = m_fixedTimestep.GetInterpolationFactor();
        const float aspectRatio = static_cast<float>(widthInPixels) / static_cast<float>(heightInPixels);

        // The camera is drawn from where it is between the last two ticks, like every other interpolated entity.
        const Core::Transform cameraTransform =
            Gameplay::CalculateViewTransform(m_gameplay, m_registry, interpolationFactor);
        const Renderer::CameraLens viewLens = Gameplay::GetViewLens(m_gameplay, m_registry);
        Renderer::View view = Renderer::CalculateView(cameraTransform, viewLens, aspectRatio);

        // The ears are where the eyes are: 3D sounds are heard from the place the scene is seen from.
        m_audio.SetListener(cameraTransform.position, cameraTransform.rotation * Core::LocalForward);

        // The scene is drawn into the HDR framebuffer in linear values, and the background with it: the color above is
        // given in sRGB, the way it was picked (see Renderer::SceneFramebuffer).
        // At the render scale (see Renderer::RenderSettings::renderScale): everything until Present is drawn at
        // sceneWidth x sceneHeight.
        // FSR 3 takes the place of the resolve of TAA (its motion it takes from TAA) and stretches the scene over the
        // screen itself, from as little as a third of its size (its ULTRA PERFORMANCE); the stretching of Present, from
        // half.
        const bool usesFsr3 =
            m_fsr3.has_value() && m_temporalAntiAliasing.has_value() && m_renderSettings.isFsr3Enabled;
        const float smallestRenderScale = usesFsr3 ? 1.0f / 3.0f : 0.5f;
        const float renderScale =
            std::clamp(Renderer::GetActiveRenderScale(m_renderSettings), smallestRenderScale, 1.0f);
        const int sceneWidth = std::max(1, static_cast<int>(std::lround(static_cast<float>(widthInPixels) * renderScale)));
        const int sceneHeight =
            std::max(1, static_cast<int>(std::lround(static_cast<float>(heightInPixels) * renderScale)));
        // The scene of the main menu stands still: several passes below make their result once and keep it.
        Renderer::StillScene& stillScene = m_menuSceneRenderer.GetStillScene();
        stillScene.BeginFrame(m_screenFlow.GetScreen() == GameScreen::MainMenu, m_renderSettings, sceneWidth,
                              sceneHeight, view.viewMatrix);

        // Temporal anti-aliasing: the camera of this frame shifted by its jitter, for every pass that draws the
        // scene; the motion of the pixels is measured with the camera as it is (see TemporalAntiAliasing).
        const glm::mat4 unjitteredViewProjection = view.projectionMatrix * view.viewMatrix;
        const bool usesTemporalAntiAliasing = !usesFsr3 && m_temporalAntiAliasing.has_value() &&
                                              m_renderSettings.antiAliasing == Renderer::AntiAliasing::TAA;
        m_screenShift = glm::vec2(0.0f);
        glm::vec2 fsr3Jitter(0.0f);
        if (usesFsr3)
        {
            fsr3Jitter = Renderer::Fsr3::CalculateJitter(
                m_fsr3FrameIndex++, Renderer::Fsr3::CalculateJitterPhaseCount(sceneWidth, widthInPixels));
            m_screenShift = Renderer::TemporalAntiAliasing::ToScreenShift(fsr3Jitter, sceneWidth, sceneHeight);
            view.projectionMatrix = Renderer::TemporalAntiAliasing::JitterProjection(view.projectionMatrix, m_screenShift);
        }
        else if (m_fsr3.has_value())
            m_fsr3->Reset();
        if (usesTemporalAntiAliasing)
        {
            m_screenShift = Renderer::TemporalAntiAliasing::ToScreenShift(m_temporalAntiAliasing->GetJitter(),
                                                                         sceneWidth, sceneHeight);
            view.projectionMatrix = Renderer::TemporalAntiAliasing::JitterProjection(view.projectionMatrix, m_screenShift);
        }
        // With FSR 3 TAA only measures the motion: it keeps the camera of the last frame (or FSR would see every pixel
        // stand still while the camera turns, and lay the frames before over this one).
        else if (m_temporalAntiAliasing.has_value() && usesFsr3)
            m_temporalAntiAliasing->ForgetHistory();
        else if (m_temporalAntiAliasing.has_value())
            m_temporalAntiAliasing->Reset();
        // The light of the frame, in the coordinates of the camera: the world and the weapon in the hands share it,
        // whatever space the weapon is drawn in. The wind first: the grass sways in the shadow map too.
        Renderer::SceneLighting lighting = Renderer::CalculateSceneLighting(view, m_renderSettings, m_level.GetSun(),
                                                                            m_level.GetFog());
        // Wrapped every hour: a float keeps its fractions of a second only while it is small, and the waves of the wind
        // jump once an hour, unnoticed.
        // At the moment of a picture of the hints the wind stops with the game; the eyes still adapt.
        const bool isWindStopped = m_hintPictures.has_value() && m_hintPictures->GetCommand().isStopped;
        m_windTime = std::fmod(m_windTime + (isWindStopped ? 0.0f : deltaTime), 3600.0f);
        lighting.windTime = m_windTime;
        if (usesFsr3)
            lighting.mipBias = Renderer::Fsr3::CalculateMipBias(sceneWidth, widthInPixels);

        // The shadow map has its own framebuffer, so it is drawn before the scene's.
        const entt::entity shadowedLight = DrawShadowMap(view, interpolationFactor, lighting);
        DrawSunShadowMap(view, interpolationFactor, lighting);
        const Renderer::LevelSunShadow* levelSunShadow = UpdateLevelSunShadow();
        if (levelSunShadow != nullptr && levelSunShadow->IsDrawn())
        {
            lighting.levelSunShadow = levelSunShadow;
            lighting.viewToLevelSun = levelSunShadow->GetWorldToTexture() * glm::inverse(view.viewMatrix);
        }

        // The scene begins here, before the passes below: its depth prepass is the depth the ambient occlusion works
        // from. The frame of temporal anti-aliasing begins before it (the last result kept as the history, not cleared).
        if (usesTemporalAntiAliasing)
            m_temporalAntiAliasing->BeginFrame(m_sceneFramebuffer, sceneWidth, sceneHeight);
        m_sceneFramebuffer.Begin(sceneWidth, sceneHeight, Renderer::ConvertSRGBToLinear(BackgroundColor));

        // The depth of the opaque world first, so the world lights every pixel only once (not in wireframe: its
        // edges are not where the faces are).
        const bool usesDepthPrepass = m_renderSettings.isDepthPrepassEnabled && !m_renderSettings.isWireframeEnabled;
        if (usesDepthPrepass)
        {
            Renderer::GLDebugGroup group("Depth prepass");
            // With temporal anti-aliasing (TAA or FSR 3) it also writes how far every pixel moved with its object.
            const bool writesObjectMotion = usesTemporalAntiAliasing || usesFsr3;
            if (writesObjectMotion)
            {
                m_objectMotion.BeginFrame(lighting.windTime);
                m_sceneFramebuffer.BeginObjectMotion();
            }
            m_renderStatistics += Renderer::DrawDepthPrepass(
                m_registry, view, interpolationFactor, m_renderAssets, m_systemShaders, m_renderSettings, lighting,
                m_skinningBuffer, writesObjectMotion ? &m_objectMotion : nullptr,
                writesObjectMotion ? m_temporalAntiAliasing->GetPreviousViewProjection(unjitteredViewProjection)
                                   : unjitteredViewProjection);
            if (writesObjectMotion)
                m_sceneFramebuffer.EndObjectMotion();
        }

        // The ambient occlusion needs the depth of the scene before the scene is drawn: from the depth prepass, or
        // drawn into its own framebuffer without it. A still scene keeps the occlusion it made (it was made with these
        // same settings, so it is on).
        if (m_ambientOcclusion.has_value())
        {
            Renderer::GLDebugGroup group("Ambient occlusion");
            const bool isKept = !stillScene.NeedsPass(Renderer::StillPass::AmbientOcclusion);
            if (isKept || m_ambientOcclusion->Update(m_registry, view, interpolationFactor, m_renderAssets,
                                                     m_systemShaders, m_renderSettings, lighting, m_skinningBuffer,
                                                     sceneWidth, sceneHeight, m_renderStatistics,
                                                     usesDepthPrepass ? &m_sceneFramebuffer : nullptr))
            {
                stillScene.CountPass(Renderer::StillPass::AmbientOcclusion);
                lighting.ambientOcclusion = &*m_ambientOcclusion;
                lighting.ambientOcclusionStrength =
                    std::clamp(m_renderSettings.ambientOcclusion.strength, 0.0f, 4.0f);
            }
        }

        // The weapon in the hands has an occlusion of its own: it is not in the depth of the scene (it is drawn over
        // the scene, with its own projection), and without it the stock lay on the hand without a shadow, a light gap
        // between them. From the depth of the weapon and the hands alone, at the same time as the scene's, before the
        // scene is drawn (the weapon is drawn last, into the scene's framebuffer).
        bool isWeaponOccluded = false;
        if (const std::optional<glm::mat4> weaponProjection = FindWeaponProjection(aspectRatio);
            weaponProjection.has_value() && m_weaponAmbientOcclusion.has_value() &&
            m_renderSettings.ambientOcclusion.isWeaponEnabled)
        {
            Renderer::GLDebugGroup group("Weapon ambient occlusion");
            const auto drawWeaponDepth = [&] {
                DrawWeaponViewModel(aspectRatio, view, interpolationFactor, lighting, true);
            };
            isWeaponOccluded = m_weaponAmbientOcclusion->Update(drawWeaponDepth, *weaponProjection,
                                                                m_renderSettings.ambientOcclusion.weaponRadius,
                                                                m_renderSettings, sceneWidth, sceneHeight);
        }

        // In the order things cover each other: the solid world, the see-through effects in it, the debug lines, the
        // weapon in the hands; then the scene goes onto the screen, and the game interface is drawn over everything.
        // Every pass is a named group of OpenGL commands, so a frame captured by RenderDoc reads as these passes.
        const Renderer::LightCounts lightCounts =
            m_lightBuffer.Upload(m_registry, view.viewMatrix, interpolationFactor, shadowedLight);
        lighting.lightCount = lightCounts.all;
        lighting.lights = m_lightBuffer.GetLights();
        // The lights and the middles of the models are in the coordinates of the camera; the walls in the world.
        const glm::mat4 cameraToWorld = glm::inverse(view.viewMatrix);
        lighting.isLightBlocked = [this, cameraToWorld](const glm::vec3& from, const glm::vec3& to)
        {
            return IsLightBlocked(glm::vec3(cameraToWorld * glm::vec4(from, 1.0f)),
                                  glm::vec3(cameraToWorld * glm::vec4(to, 1.0f)));
        };
        lighting.dynamicLightCount = lightCounts.dynamic;
        lighting.lightmap = m_lightmapTexture.has_value() ? &*m_lightmapTexture : nullptr;
        lighting.fireLightmap = m_fireLightmapTexture.has_value() ? &*m_fireLightmapTexture : nullptr;
        lighting.fireCount = m_fireBuffer.Upload(m_registry, m_level.GetFireLights());
        lighting.probes = m_lightProbes.has_value() ? &*m_lightProbes : nullptr;

        // The beams of the sun for every pixel (see Renderer::SunShafts), where the shadow of the level is drawn.
        const bool drawsPixelShafts = m_sunShafts.has_value() && m_fogVolume.has_value() && lighting.probes != nullptr &&
                                      levelSunShadow != nullptr && levelSunShadow->IsDrawn();
        if (m_fogVolume.has_value() && lighting.probes != nullptr)
        {
            m_fogVolume->Update(view, *lighting.probes, lighting.fog, m_level.GetSun().towardsSun, levelSunShadow,
                                m_renderSettings.shadows.forwardScattering,
                                m_renderSettings.shadows.lightShaftStrength, drawsPixelShafts);
            lighting.fogVolume = &m_fogVolume->GetTexture();
        }

        // This frame's part of the map of the clouds, before the scene: the sky reads it.
        // In a still scene they stop once made (counted only when the map is there: its noise is made on a thread).
        const bool hasClouds = m_clouds.has_value() && m_renderSettings.clouds.isEnabled;
        if (hasClouds && stillScene.NeedsPass(Renderer::StillPass::Clouds))
        {
            m_clouds->Update(m_gameplay.effects.time, m_renderSettings.clouds, m_level.GetSun(), lighting.fog.color,
                             Renderer::ConvertSRGBToLinear(Renderer::SkyTopColorSRGB),
                             m_renderSettings.clouds.updateParts);
            if (m_clouds->IsReady())
                stillScene.CountPass(Renderer::StillPass::Clouds);
        }

        // What shiny surfaces reflect: seen from the probes once, after the clouds (they are in the sky it reflects).
        lighting.reflections = UpdateReflectionProbes(lighting, hasClouds, interpolationFactor);

        // The shadow the weapon in the hands and the hands throw on each other (see Renderer/WeaponShadow.h), from the
        // light that lights them most: the sun, where the way to it from the eyes is open, or a lamp. Its map holds
        // the sphere around the weapon, seen along that light; drawn before the scene, which has its own framebuffer.
        Renderer::SceneLighting weaponShadowing;
        if (const std::optional<glm::mat4> weaponProjection = FindWeaponProjection(aspectRatio);
            weaponProjection.has_value() && m_renderSettings.shadows.isWeaponEnabled)
        {
            const auto& weaponViewModel = m_registry.get<Gameplay::WeaponViewModel>(m_gameplay.player);
            const glm::mat4 weaponMatrix = Gameplay::CalculateWeaponViewModelMatrix(weaponViewModel);
            const glm::vec3 weaponCenter = glm::vec3(weaponMatrix[3]);
            const float weaponRadius = glm::length(m_renderAssets.models.Get(weaponViewModel.model).size) * 0.5f *
                                       glm::length(glm::vec3(weaponMatrix[0])) * Renderer::WeaponShadowMargin;

            // A ray from the eyes to the sun: open if it reaches the sky (or nothing) before 500 m. Light goes through
            // clip, like shots.
            const glm::dvec3 eyes(view.position);
            const World::TraceResult towardsSun = World::TraceBox(
                m_level.GetShotBrushes(), eyes, eyes + glm::dvec3(m_level.GetSun().towardsSun) * 500.0,
                glm::dvec3(0.0));
            const bool seesSun = towardsSun.fraction >= 1.0 || towardsSun.hasHitSky;

            const std::optional<Renderer::WeaponShadowLight> shadowLight = Renderer::ChooseWeaponShadowLight(
                lighting.lights, lighting.dynamicLightCount, weaponCenter,
                seesSun ? lighting.probeSunColor : glm::vec3(0.0f), lighting.sunDirection, m_weaponShadowLight);
            m_weaponShadowLight.reset();
            if (shadowLight.has_value())
            {
                Renderer::GLDebugGroup group("Weapon shadow map");
                m_weaponShadowLight = shadowLight->lightIndex;
                const glm::mat4 shadowMatrix =
                    Renderer::CalculateWeaponShadowMatrix(weaponCenter, weaponRadius, shadowLight->towardsLight);
                m_weaponShadowMap.Begin(Renderer::WeaponShadowMapSize);
                const Renderer::View shadowView{.projectionMatrix = shadowMatrix};
                DrawWeaponViewModel(aspectRatio, view, interpolationFactor, lighting, true, &shadowView);
                weaponShadowing.weaponShadowMap = &m_weaponShadowMap;
                weaponShadowing.weaponShadowLight = shadowLight->lightIndex;
                weaponShadowing.viewToWeaponShadow = shadowMatrix;
            }
        }

        const Renderer::PlanarReflection* waterReflection =
            DrawWaterReflection(view, lighting, hasClouds, interpolationFactor, sceneWidth, sceneHeight);
        DrawCreatureReflections(view, lighting, interpolationFactor, sceneWidth, sceneHeight);
        // Back to the scene, begun above, after the passes that drew into framebuffers of their own.
        m_sceneFramebuffer.Resume();
        lighting.inverseScreenSize = 1.0f / glm::vec2(static_cast<float>(sceneWidth), static_cast<float>(sceneHeight));

        // The reflections found on the screen: over the depth of the ambient occlusion, in the last frame's picture.
        const bool usesScreenReflections = m_renderSettings.reflections.isEnabled &&
                                           m_renderSettings.reflections.isScreenSpaceEnabled &&
                                           lighting.ambientOcclusion != nullptr;
        lighting.screenReflections = usesScreenReflections && m_screenReflections.HasHistory(sceneWidth, sceneHeight)
                                         ? &m_screenReflections
                                         : nullptr;
        {
            Renderer::GLDebugGroup group("World");
            m_renderStatistics += Renderer::DrawMeshes(m_registry, view, interpolationFactor, m_renderAssets,
                                                      m_systemShaders, m_renderSettings, lighting, m_skinningBuffer,
                                                      {.followsDepthPrepass = usesDepthPrepass});
        }
        {
            Renderer::GLDebugGroup group("Sky");
            m_renderStatistics +=
                Renderer::DrawSky(m_registry, view, m_renderAssets, m_systemShaders, m_renderSettings,
                                  hasClouds ? &*m_clouds : nullptr, m_level.GetSun(), lighting.fog);
        }
        {
            // The leaves in the wind, the crows and the drops of blood, solid like the world: the water and the fog are drawn
            // over them, and TAA and FSR 3 know their depth and how they moved.
            Renderer::GLDebugGroup group("Wind litter");
            const bool writesObjectMotion = usesTemporalAntiAliasing || usesFsr3;
            const glm::mat4 previousViewProjection =
                writesObjectMotion ? m_temporalAntiAliasing->GetPreviousViewProjection(unjitteredViewProjection)
                                   : unjitteredViewProjection;
            DrawWindLitter(view, lighting, writesObjectMotion ? &previousViewProjection : nullptr);
        }
        // FSR 3: the scene before its transparent things, for the reactive mask (see Renderer::Fsr3::CaptureOpaque).
        if (usesFsr3)
            m_fsr3->CaptureOpaque(m_sceneFramebuffer);
        {
            Renderer::GLDebugGroup group("Water");
            m_renderStatistics += m_waterRenderer.Draw(m_registry, view, m_renderAssets, m_systemShaders, lighting,
                                                       m_sceneFramebuffer, m_windTime, waterReflection, levelSunShadow);
        }
        {
            // The marks on the walls under the fog, like the walls. Then the fog, and the flames and the sparks, which shine
            // through it.
            Renderer::GLDebugGroup group("Effects");
            DrawMarks(view, lighting);
            DrawFogWisps(view, lighting);
            DrawEffects(view, lighting);
        }
        // The lines around the things to pick up, over the fog: they must be seen from afar. With motion blur they are
        // drawn after it, for it would smear a bright thin line into a wide band; without it here, so the reactive mask of
        // FSR 3 knows them.
        const bool drawsMotionBlur = m_motionBlur.has_value() && !stillScene.IsStill();
        const auto drawPickupOutlines = [&]
        {
            if (!m_gameplay.arePickupOutlinesEnabled)
                return;
            Renderer::GLDebugGroup group("Pickup outlines");
            m_renderStatistics.drawCallCount += Renderer::DrawModelOutlines(
                m_registry, view, interpolationFactor, m_renderAssets,
                m_renderAssets.shaders.Get(m_systemShaders.modelOutline),
                glm::vec2(static_cast<float>(sceneWidth), static_cast<float>(sceneHeight)), BindScreenExposure());
        };
        if (!drawsMotionBlur)
            drawPickupOutlines();
        // Where the water and the effects changed the scene. Before the sun shafts, which brighten the fog everywhere,
        // and before the weapon, whose pixels are opaque and have their motion.
        if (usesFsr3)
            m_fsr3->GenerateReactiveMask(m_sceneFramebuffer);
        if (drawsPixelShafts)
        {
            Renderer::GLDebugGroup group("Sun shafts");
            m_sunShafts->Apply(m_sceneFramebuffer, view, lighting.fog, *levelSunShadow, m_level.GetSun().towardsSun,
                               lighting.probes->fogSunLight, m_renderSettings.shadows.forwardScattering,
                               m_renderSettings.shadows.lightShaftStrength, m_renderSettings.isIntegratedGPU ? 4 : 2,
                               !stillScene.NeedsPass(Renderer::StillPass::SunShafts));
            stillScene.CountPass(Renderer::StillPass::SunShafts);
        }

        // The picture so far is what the next frame's puddles reflect: before the motion blur smears it and before
        // the weapon, which the depth of the scene does not hold.
        // A still scene keeps the first picture it took.
        if (usesScreenReflections)
        {
            if (stillScene.NeedsPass(Renderer::StillPass::ScreenReflections))
            {
                Renderer::GLDebugGroup group("Screen reflections history");
                m_screenReflections.Capture(m_sceneFramebuffer, view.projectionMatrix * view.viewMatrix);
                stillScene.CountPass(Renderer::StillPass::ScreenReflections);
            }
        }
        else
            m_screenReflections.Reset();

        // The world smeared along the motion of the camera, before what moves with the eyes: the weapon in the hands.
        // Nothing to smear in a still scene.
        if (drawsMotionBlur)
        {
            {
                Renderer::GLDebugGroup group("Motion blur");
                m_motionBlur->Apply(m_sceneFramebuffer, view.projectionMatrix * view.viewMatrix,
                                    m_renderSettings.motionBlur);
            }
            drawPickupOutlines();
        }

        // Where the pixels of the world were a frame ago, before the weapon clears the depth of the world.
        if (usesTemporalAntiAliasing || usesFsr3)
        {
            Renderer::GLDebugGroup group("TAA motion");
            m_temporalAntiAliasing->CaptureMotion(m_sceneFramebuffer, unjitteredViewProjection);
        }

        AddDebugLines(interpolationFactor);
        const glm::vec2 viewportSize(static_cast<float>(widthInPixels), static_cast<float>(heightInPixels));
        const glm::vec2 sceneSize(static_cast<float>(sceneWidth), static_cast<float>(sceneHeight));

        {
            Renderer::GLDebugGroup group("Debug lines");

            // The line width is given at 100% display scale, like the debug overlay: on a 4K monitor at 200% it doubles.
            m_debugLineRenderer.Draw(m_debugLines, view, m_renderAssets.shaders.Get(m_systemShaders.debugLines),
                                     sceneSize, DebugLineWidth * m_window.GetDisplayScale() * renderScale);
        }
        {
            Renderer::GLDebugGroup group("Weapon");
            // The weapon reads its own occlusion (see above); the scene's is that of the wall behind it.
            Renderer::SceneLighting weaponLighting = lighting;
            weaponLighting.ambientOcclusion = isWeaponOccluded ? &*m_weaponAmbientOcclusion : nullptr;
            weaponLighting.screenReflections = nullptr;
            weaponLighting.creatureReflection = nullptr;
            weaponLighting.ambientScale = WeaponAmbientScale;
            weaponLighting.weaponShadowMap = weaponShadowing.weaponShadowMap;
            weaponLighting.weaponShadowLight = weaponShadowing.weaponShadowLight;
            weaponLighting.viewToWeaponShadow = weaponShadowing.viewToWeaponShadow;
            DrawWeaponViewModel(aspectRatio, view, interpolationFactor, weaponLighting);

            // With temporal anti-aliasing, how far the pixels of the weapon moved with it, in place of the motion of the
            // world behind them (the motion of the world was captured above).
            if ((usesTemporalAntiAliasing || usesFsr3) && FindWeaponProjection(aspectRatio).has_value())
            {
                m_weaponMotion.BeginFrame(0.0f);
                m_sceneFramebuffer.BeginObjectMotion();
                DrawWeaponViewModel(aspectRatio, view, interpolationFactor, weaponLighting, false, nullptr,
                                    &m_weaponMotion);
                m_sceneFramebuffer.EndObjectMotion();
                m_temporalAntiAliasing->CaptureWeaponMotion(m_sceneFramebuffer, *FindWeaponProjection(aspectRatio),
                                                            view.projectionMatrix);
            }
        }
        // The frame blended into the frames before, the weapon with it (the edges of everything drawn so far).
        if (usesTemporalAntiAliasing)
        {
            Renderer::GLDebugGroup group("TAA resolve");
            m_temporalAntiAliasing->Resolve(m_sceneFramebuffer, FindWeaponProjection(aspectRatio).has_value());
        }
        else if (usesFsr3 && m_temporalAntiAliasing->GetMotion() != nullptr)
        {
            Renderer::GLDebugGroup group("FSR 3");
            m_fsr3->Dispatch(m_sceneFramebuffer, *m_temporalAntiAliasing->GetDepth(), *m_temporalAntiAliasing->GetMotion(),
                             {.renderWidth = sceneWidth,
                              .renderHeight = sceneHeight,
                              .displayWidth = widthInPixels,
                              .displayHeight = heightInPixels,
                              .jitter = fsr3Jitter,
                              .nearPlane = viewLens.nearPlane,
                              .farPlane = viewLens.farPlane,
                              .verticalFOV = viewLens.verticalFOV,
                              .deltaTime = deltaTime});
        }
        // How bright the finished scene is, before it goes onto the screen. In a still scene it settles and stays.
        if (m_eyeAdaptation.has_value() && stillScene.NeedsPass(Renderer::StillPass::EyeAdaptation))
        {
            Renderer::GLDebugGroup group("Eye adaptation");
            m_eyeAdaptation->Update(m_sceneFramebuffer, m_renderSettings.eyeAdaptation, deltaTime);
            stillScene.CountPass(Renderer::StillPass::EyeAdaptation);
        }
        // The screen blurred behind the weapon wheel, as it opens (made from the chain of bloom, see Present).
        float screenBlur = 0.0f;
        if (const auto* weaponWheel = m_registry.try_get<Gameplay::WeaponWheel>(m_gameplay.player))
            screenBlur = Gameplay::CalculateWeaponWheelBlur(*weaponWheel);
        // The glow around bright light, from the finished scene.
        if (m_bloom.has_value())
        {
            Renderer::GLDebugGroup group("Bloom");
            m_bloom->Update(m_sceneFramebuffer, m_renderSettings.bloom, screenBlur > 0.0f);
        }
        // The color table of the grade, made again only when the grade has changed (the Post effects window): 32 thousand
        // colors graded on the CPU, a fraction of a millisecond.
        if (!m_colorGradeTable.has_value() || m_colorGradeOfTable != m_renderSettings.colorGrade.grade)
        {
            PROFILE_ZONE_NAMED("Build color grade table");
            m_colorGradeOfTable = m_renderSettings.colorGrade.grade;
            m_colorGradeTable = Renderer::GLTexture::CreateVolume(
                Renderer::BuildColorGradeTable(m_colorGradeOfTable), Renderer::ColorGradeTableSize,
                Renderer::ColorGradeTableSize, Renderer::ColorGradeTableSize, 4);
        }
        // How strongly the last blow to the player still splits the colors (see Gameplay::DamageReaction).
        float blowAberration = 0.0f;
        if (m_registry.valid(m_gameplay.player))
            if (const auto* reaction = m_registry.try_get<Gameplay::DamageReaction>(m_gameplay.player))
                blowAberration = m_options.gameplay.arePainEffectsEnabled ? reaction->aberration : 0.0f;
        {
            Renderer::GLDebugGroup group("Present");
            const Renderer::SceneFramebuffer::PresentShaders presentShaders{
                .present = m_renderAssets.shaders.Get(m_systemShaders.present),
                .fxaa = m_renderAssets.shaders.Get(m_systemShaders.fxaa),
                .fsrUpscale = m_renderAssets.shaders.Get(m_systemShaders.fsrUpscale),
                .fsrSharpen = m_renderAssets.shaders.Get(m_systemShaders.fsrSharpen),
            };
            m_sceneFramebuffer.Present(presentShaders, m_renderSettings,
                                       m_eyeAdaptation.has_value() ? &*m_eyeAdaptation : nullptr,
                                       m_bloom.has_value() ? &*m_bloom : nullptr,
                                       m_renderSettings.colorGrade.isEnabled ? &*m_colorGradeTable : nullptr,
                                       blowAberration, widthInPixels, heightInPixels, screenBlur);
        }
    }

    void Application::Render(const Core::FrameStatistics& frameStatistics, float deltaTime)
    {
        PROFILE_ZONE();

        const int widthInPixels = m_window.GetWidthInPixels();
        const int heightInPixels = m_window.GetHeightInPixels();

        // Nothing drawn, nothing counted: a minimized window shows zeros in the Debug views window.
        m_renderStatistics = {};

        // The sweep measures the GPU over the whole frame, up to the swap.
        if (m_GPUFrameTimer.has_value())
            m_GPUFrameTimer->Begin();

        // A minimized window has a height of 0: there is nothing to draw, and the aspect ratio would divide by zero.
        if (widthInPixels > 0 && heightInPixels > 0)
        {
            // Paused: the level stands still behind the pause menu, as it was when the game was paused, blurred and dark
            // (see Renderer::PauseBackdrop), and is not drawn again; else the scene, drawn and put onto the screen.
            const Renderer::GLShaderProgram& backdropProgram = m_renderAssets.shaders.Get(m_systemShaders.pauseBackdrop);
            if (!m_isPaused || !m_pauseBackdrop.IsCaptured(widthInPixels, heightInPixels))
            {
                DrawScene(widthInPixels, heightInPixels, deltaTime);
                // The first frame of the pause: the scene just drawn is kept.
                if (m_isPaused)
                    m_pauseBackdrop.Capture(widthInPixels, heightInPixels, backdropProgram);
            }
            if (m_isPaused)
            {
                Renderer::GLDebugGroup group("Pause backdrop");
                m_renderStatistics.drawCallCount += m_pauseBackdrop.Draw(m_gameUI.GetPauseDarkening(), backdropProgram);
            }
            const glm::vec2 viewportSize(static_cast<float>(widthInPixels), static_cast<float>(heightInPixels));

            // --screenshot: the scene alone, before the interface is drawn over it (behind the main menu, or the level when
            // the game went straight into it).
            if (m_isScreenshotRun && (m_screenFlow.GetScreen() == GameScreen::MainMenu || IsInLevel()) &&
                m_screenFlow.GetTimeShown() >= ScreenshotDelay)
                SaveMenuSceneScreenshot();
            if (m_recordingFramesLeft > 0 && (m_screenFlow.GetScreen() == GameScreen::MainMenu || IsInLevel()) &&
                m_screenFlow.GetTimeShown() >= ScreenshotDelay)
                SaveRecordingFrame();

            // The title of the main menu and the fog behind the items of the menus under the mouse: under their text and
            // under the fade, which are in the interface. The pause menu has PAUSED in the interface, no title here.
            const bool isMainMenu = m_screenFlow.GetScreen() == GameScreen::MainMenu;
            if (isMainMenu || m_isPaused)
            {
                std::vector<Renderer::MenuFogPatch> patches;
                for (const UI::MenuFog& fog : m_gameUI.GetMenuFogs())
                    patches.push_back({.rect = fog.rect, .strength = fog.strength, .seed = fog.seed});
                m_renderStatistics.drawCallCount +=
                    m_menuSceneRenderer.Draw(m_renderAssets, m_systemShaders, viewportSize, m_screenFlow.GetTimeShown(),
                                             isMainMenu ? m_gameUI.GetMainMenuTitleOpacity() : 0.0f, patches);
            }

            // The ring of the weapon wheel, under the icons the HUD puts on it; with the HUD, not over the pause menu.
            if (IsInLevel() && !m_isPaused)
                DrawWeaponWheel(viewportSize);

            // The game interface over everything (the HUD); it gets the mouse only while the cursor is free (the debug overlay
            // is open).
            // At the moment of a picture of the hints it stands still with the game.
            const bool isHUDStopped = m_hintPictures.has_value() && m_hintPictures->GetCommand().isStopped;
            const bool isInPicture =
                !m_hintPictures.has_value() || m_hintPictures->IsDone() || m_hintPictures->GetScene().isInterfaceShown;
            if (Gameplay::CalculateHintOpacity(m_gameplay.letters.hint) > 0.0f)
                m_gameUI.SetLetterPrompt(DescribePrompt(Input::Action::OpenLetters));
            if (Gameplay::CalculateHintOpacity(m_gameplay.flashlight.hint) > 0.0f)
                m_gameUI.SetFlashlightPrompt(DescribePrompt(Input::Action::ToggleFlashlight));
            m_gameUI.UpdateHUD(m_gameplay, m_registry, viewportSize, isHUDStopped ? 0.0f : deltaTime,
                               IsInLevel() && !m_isPaused && isInPicture);
            // The black between screens, or of quitting (smoothstep over QuitFadeDuration, like the fades of ScreenFlow).
            float darkness = m_screenFlow.GetDarkness();
            if (m_quitTime.has_value())
            {
                const float t = std::clamp(*m_quitTime / QuitFadeDuration, 0.0f, 1.0f);
                darkness = std::max(darkness, t * t * (3.0f - 2.0f * t));
            }
            m_gameUI.SetFade(darkness);
            m_gameUI.Update(viewportSize, !m_isMouseCaptured);
            {
                Renderer::GLDebugGroup group("Game interface");
                m_renderStatistics.drawCallCount +=
                    m_gameUI.Render(viewportSize, m_renderAssets.shaders.Get(m_systemShaders.gameUI));
            }
        }

        // The lines of this frame are drawn (or, in a minimized window, dropped); the next frame adds its own.
        m_debugLines.Clear();

        // The overlay is drawn last, on top of the game.
        {
            Renderer::GLDebugGroup group("Debug overlay");
            m_debugOverlay.Draw({
                .frameStatistics = frameStatistics,
                .window = m_window,
                .frameLimiter = m_frameLimiter,
                .renderAssets = m_renderAssets,
                .registry = m_registry,
                .renderSettings = m_renderSettings,
                .renderStatistics = m_renderStatistics,
                .eyeAdaptation = m_eyeAdaptation.has_value() ? &*m_eyeAdaptation : nullptr,
                .levelStatistics = m_level.GetStatistics(),
                .isLevelReloadRequested = m_isLevelReloadRequested,
                .lightmap = m_lightmapControls,
                .sun = m_level.GetSun(),
                .saveRequests = m_saveRequests,
                .episodes = m_episodes,
                .levelPath = m_levelPath,
                .requestedLevelPath = m_requestedLevelPath,
                .isLevelRestartRequested = m_isLevelRestartRequested,
                .inputBindings = m_inputBindings,
                .collisionSettings = m_collisionSettings,
                .logHistory = *m_logHistory,
                .audio = m_audio,
                .gameplay = m_gameplay,
            });
        }

        if (m_isBenchmarkScreenshotDue)
        {
            m_isBenchmarkScreenshotDue = false;
            SaveBenchmarkScreenshot();
        }
        if (m_hintPictures.has_value())
            FinishHintPicture();

        // With V-Sync the driver may wait here for the monitor: the wait gets its own zone, so it is not taken for a slow
        // Render.
        if (m_GPUFrameTimer.has_value())
            m_GPUFrameTimer->End();
        {
            PROFILE_ZONE_NAMED("Swap buffers");
            m_window.SwapBuffers();
        }

        // The GPU times of the zones of earlier frames that are ready by now.
        Renderer::CollectGPUProfiling();
    }

    void Application::RenderBakeScreen()
    {
        PROFILE_ZONE();

        // A minimized window has nothing to draw into; the bake goes on anyway.
        const int widthInPixels = m_window.GetWidthInPixels();
        const int heightInPixels = m_window.GetHeightInPixels();
        if (widthInPixels > 0 && heightInPixels > 0)
        {
            Renderer::SetViewport(widthInPixels, heightInPixels);
            Renderer::ClearFrame(glm::vec4(0.05f, 0.05f, 0.05f, 1.0f));
            m_debugOverlay.DrawBakeScreen(m_window, m_lightmapControls);
        }
        m_window.SwapBuffers();
    }

    UI::LoadingLevel Application::DescribeLoadingLevel(std::string_view levelPath) const
    {
        UI::LoadingLevel level{.name = World::GetLevelName(levelPath)};

        // Its number: the episode, then the level in it, both from 1 ("1-1"); its name and bars from its episode.
        for (std::size_t episodeIndex = 0; episodeIndex < m_episodes.size(); ++episodeIndex)
        {
            const World::Episode& episode = m_episodes[episodeIndex];
            const auto found = std::ranges::find(episode.levelPaths, levelPath);
            if (found == episode.levelPaths.end())
                continue;

            const auto levelIndex = static_cast<std::size_t>(found - episode.levelPaths.begin());
            level.number = std::format("{}-{}", episodeIndex + 1, levelIndex + 1);
            level.name = World::GetLevelTitle(episode, levelIndex);
            level.barPath = episode.loadingBarPath;
            break;
        }

        const std::string picturePath = std::format("UI/Images/Loading/{}.png", World::GetLevelName(levelPath));
        if (std::filesystem::exists(m_assetsDirectory / picturePath))
            level.picturePath = picturePath;
        return level;
    }

    void Application::LoadLevelOnLoadingScreen(const std::string& levelPath)
    {
        // Between the steps the screen is drawn with the groove filled as far as the loading has got. The window takes its
        // events meanwhile, so Windows does not take the game for hung; a key pressed then is forgotten in the next frame.
        ChangeLevel(levelPath, [this](float progress)
        {
            m_loadingProgress = progress;
            m_window.ProcessEvents(m_inputDevices);
            RenderLoadingScreen(0.0f);
        });
        m_loadingProgress = 1.0f;
    }

    void Application::RenderLoadingScreen(float darkness)
    {
        PROFILE_ZONE();

        // A minimized window has nothing to draw into; the loading goes on anyway.
        const int widthInPixels = m_window.GetWidthInPixels();
        const int heightInPixels = m_window.GetHeightInPixels();
        if (widthInPixels > 0 && heightInPixels > 0)
        {
            const glm::vec2 viewportSize(static_cast<float>(widthInPixels), static_cast<float>(heightInPixels));
            Renderer::SetViewport(widthInPixels, heightInPixels);
            Renderer::ClearFrame(glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));

            // The black of the fade is a document of the interface, under the fill drawn after it: the fill fades by its
            // own opacity instead.
            m_gameUI.SetFade(darkness);
            m_gameUI.Update(viewportSize, false);
            m_gameUI.Render(viewportSize, m_renderAssets.shaders.Get(m_systemShaders.gameUI));
            if (const std::optional<glm::vec4> rect = m_gameUI.GetLoadingFillRect())
            {
                const float time = std::chrono::duration<float>(Core::Clock::now() - m_loadingScreenStart).count();
                m_loadingFillRenderer.Draw(*rect, viewportSize, time, m_loadingProgress, 1.0f - darkness,
                                           m_renderAssets.shaders.Get(m_systemShaders.loadingFill));
            }
        }
        m_window.SwapBuffers();
    }

    void Application::SaveBenchmarkScreenshot()
    {
        // A minimized window has no pixels to read.
        if (m_window.GetWidthInPixels() <= 0 || m_window.GetHeightInPixels() <= 0)
            return;

        const std::filesystem::path path = Platform::GetExecutableDirectory() / BenchmarkScreenshotFileName;
        const Core::Image frame = Renderer::ReadFramePixels(m_window.GetWidthInPixels(), m_window.GetHeightInPixels());
        if (const std::expected<void, std::string> saved = Core::SaveImageFile(path, frame); !saved.has_value())
            Core::Log::Write(LogCategory::Core, LogLevel::Error, "Benchmark screenshot not saved: {}", saved.error());
        else
            Core::Log::Write(LogCategory::Core, LogLevel::Info, "Benchmark screenshot saved: {}", Core::ToUTF8String(path));
    }

    void Application::SaveMenuSceneScreenshot()
    {
        m_isScreenshotRun = false;
        m_window.RequestClose();
        if (m_window.GetWidthInPixels() <= 0 || m_window.GetHeightInPixels() <= 0)
            return;

        const std::filesystem::path path = Platform::GetExecutableDirectory() / ScreenshotFileName;
        const Core::Image frame = Renderer::ReadFramePixels(m_window.GetWidthInPixels(), m_window.GetHeightInPixels());
        if (const std::expected<void, std::string> saved = Core::SaveImageFile(path, frame); !saved.has_value())
            Core::Log::Write(LogCategory::Core, LogLevel::Error, "Screenshot not saved: {}", saved.error());
        else
            Core::Log::Write(LogCategory::Core, LogLevel::Info, "Screenshot saved: {}", Core::ToUTF8String(path));
    }

    void Application::PrepareHintPicture()
    {
        if (m_hintPictures->IsDone())
            return;
        const HintPictureRun::Command command = m_hintPictures->GetCommand();
        const HintScene& scene = m_hintPictures->GetScene();
        if (command.isSceneStart)
        {
            // The level as it is at its start, but for the player, who stands where the scene says, and the dogs of the
            // map, which are away.
            m_level.SetPlayerStart(MakePlayerStart(m_hintTrialPlace.value_or(scene.place)));
            ResetLevel();
            m_gameplay.fogWisps.settings.count = scene.isWindSeen ? m_hintFogWispCount : 0;
            m_gameplay.windLitter.settings.count = scene.isWindSeen ? m_hintLitterCount : 0;
            m_gameplay.effects.blood.settings.dropCount = scene.moment == HintMoment::Shot ? 0 : m_hintBloodCount;
            Gameplay::DestroyMonsters(m_registry, m_gameplay.monsters);
            m_gameplay.monsters.clear();
            if (scene.dogDistance > 0.0f)
            {
                const World::MonsterStart start = Gameplay::PlaceDogInFront(
                    m_registry.get<Core::Transform>(m_gameplay.player),
                    m_registry.get<Physics::CharacterBody>(m_gameplay.player).halfExtents,
                    m_registry.get<Gameplay::LookAngles>(m_gameplay.player).yaw, scene.dogDistance);
                m_gameplay.monsters = Gameplay::SpawnMonsters(m_registry, m_renderAssets, std::span(&start, 1));
            }
            // So are the things to pick up of the map: only those of the scene.
            Gameplay::DestroyPickups(m_registry, m_gameplay.pickups);
            const glm::vec3 feet = m_registry.get<Core::Transform>(m_gameplay.player).position -
                                   glm::vec3(0.0f, static_cast<float>(World::PlayerHalfExtents.y), 0.0f);
            m_gameplay.pickups = Gameplay::SpawnPickups(
                m_registry, m_renderAssets,
                Gameplay::PlacePickupsInFront(feet, m_registry.get<Gameplay::LookAngles>(m_gameplay.player).yaw,
                                              scene.pickups, scene.pickupDistance, 1.0f));
        }
        if (command.isPictureStart)
        {
            // Never saved: the file of the options stays the player's.
            UI::GameOptions options = GetHintPictureOptions(m_hintPictureOptions);
            m_hintPictures->GetPicture().choose(options);
            ApplyGameOptions(options);
        }
        m_registry.get<Gameplay::LookAngles>(m_gameplay.player).yaw += glm::radians(command.turn);
        if (command.isSceneStart)
        {
            // A player starts with the axe alone: the scenes with the shotgun are given it, loaded.
            auto& weapons = m_registry.get<Gameplay::WeaponSwitch>(m_gameplay.player);
            auto& ammo = m_registry.get<Gameplay::Ammo>(m_gameplay.player);
            ammo.counts = ammo.maximums;
            if (scene.isShotgunHeld)
                Gameplay::GiveWeapon(weapons, Gameplay::WeaponSlot::Shotgun);
            else
                Gameplay::RequestWeapon(weapons, Gameplay::WeaponSlot::Axe);
        }
        if (command.isShotDue)
            m_registry.get<Gameplay::Weapon>(m_gameplay.player).isFireRequested = true;
        if (command.isBlowDue)
        {
            // The bite of a dog, as the player will see it in the game; from straight ahead, where the dog stands.
            const glm::vec3 position = m_registry.get<Core::Transform>(m_gameplay.player).position;
            const float yaw = m_registry.get<Gameplay::LookAngles>(m_gameplay.player).yaw;
            const glm::vec3 source = position + glm::vec3(-std::sin(yaw), 0.0f, -std::cos(yaw));
            Gameplay::DamagePlayer(m_gameplay, m_registry, m_audio,
                                   {.amount = m_gameplay.dogSettings.damage, .sourcePosition = source});
        }
    }

    void Application::FinishHintPicture()
    {
        if (m_hintPictures->IsDone())
            return;
        const HintPictureRun::Command command = m_hintPictures->GetCommand();
        const bool hasPixels = m_window.GetWidthInPixels() > 0 && m_window.GetHeightInPixels() > 0;
        if (command.isKeepDue && hasPixels)
            m_hintOlderFrame = Renderer::ReadFramePixels(m_window.GetWidthInPixels(), m_window.GetHeightInPixels());
        if (command.isSaveDue && hasPixels)
        {
            const HintScene& scene = m_hintPictures->GetScene();
            const std::filesystem::path directory = Platform::GetExecutableDirectory() / HintPictureDirectoryName;
            std::error_code error;
            std::filesystem::create_directories(directory, error);
            const std::filesystem::path path = directory / std::format("{}.png", m_hintPictures->GetPicture().file);
            Core::Image frame = Renderer::ReadFramePixels(m_window.GetWidthInPixels(), m_window.GetHeightInPixels());
            if (m_hintPictures->GetPicture().isTorn && m_hintOlderFrame.pixels.size() == frame.pixels.size())
                frame = TearHintPicture(m_hintOlderFrame, frame);
            const Core::Image picture = CutHintPicture(frame, m_hintTrialPlace.has_value() ? 1.0f : scene.width, scene.middle);
            if (const std::expected<void, std::string> saved = Core::SaveImageFile(path, picture); !saved.has_value())
                Core::Log::Write(LogCategory::Core, LogLevel::Error, "Picture not saved: {}", saved.error());
            else
                Core::Log::Write(LogCategory::Core, LogLevel::Info, "Picture saved: {}", Core::ToUTF8String(path));
        }
        m_hintPictures->Advance();
        if (m_hintPictures->IsDone())
            m_window.RequestClose();
    }

    void Application::SaveRecordingFrame()
    {
        const std::filesystem::path directory = Platform::GetExecutableDirectory() / RecordingDirectoryName;
        if (m_recordedFrameCount == 0)
        {
            std::error_code error;
            std::filesystem::create_directories(directory, error);
        }
        ++m_recordedFrameCount;
        --m_recordingFramesLeft;

        // Packing a PNG takes longer than drawing the frame: on threads, a few at a time (every one holds a picture of the
        // whole screen).
        constexpr std::size_t LargestWriteCount = 4;
        if (m_recordingWrites.size() >= LargestWriteCount)
        {
            m_recordingWrites.front().wait();
            m_recordingWrites.erase(m_recordingWrites.begin());
        }
        m_recordingWrites.push_back(std::async(
            std::launch::async,
            [path = directory / std::format("Frame{:04}.png", m_recordedFrameCount),
             frame = Renderer::ReadFramePixels(m_window.GetWidthInPixels(), m_window.GetHeightInPixels())]
            {
                if (const std::expected<void, std::string> saved = Core::SaveImageFile(path, frame); !saved.has_value())
                    Core::Log::Write(LogCategory::Core, LogLevel::Error, "Frame not saved: {}", saved.error());
            }));

        if (m_recordingFramesLeft == 0)
        {
            // The destructors of the futures wait for the last frames.
            m_recordingWrites.clear();
            Core::Log::Write(LogCategory::Core, LogLevel::Info, "Recording saved: {} frames in {}", m_recordedFrameCount,
                             Core::ToUTF8String(directory));
            m_window.RequestClose();
        }
    }

    entt::entity Application::DrawShadowMap(const Renderer::View& view, float interpolationFactor,
                                            Renderer::SceneLighting& lighting)
    {
        if (!m_renderSettings.shadows.isEnabled)
            return entt::null;

        // The first spot that throws shadows (the flashlight; one at a time, see Renderer::Light::castsShadows).
        entt::entity shadowedLight = entt::null;
        const auto lights = m_registry.view<const Core::Transform, const Renderer::Light>();
        for (const entt::entity entity : lights)
        {
            const Renderer::Light& light = lights.get<const Renderer::Light>(entity);
            if (light.castsShadows && light.type == Renderer::LightType::Spot)
            {
                shadowedLight = entity;
                break;
            }
        }
        if (shadowedLight == entt::null)
            return entt::null;

        // The scene seen from the light, where it is drawn this frame (as the light buffer places it).
        const Renderer::Light& light = lights.get<const Renderer::Light>(shadowedLight);
        const Core::Transform transform = Core::CalculateDrawnTransform(m_registry, shadowedLight, interpolationFactor);
        const glm::mat4 shadowMatrix =
            Renderer::CalculateSpotShadowMatrix(transform.position, transform.rotation, light.outerConeAngle, light.range);
        {
            Renderer::GLDebugGroup group("Shadow map");
            m_shadowMap.Begin(std::clamp(m_renderSettings.shadows.mapSize, 256, 8192));
            m_renderStatistics += Renderer::DrawShadowCasters(m_registry, shadowMatrix, transform.position,
                                                              interpolationFactor, m_renderAssets, m_systemShaders,
                                                              m_renderSettings, lighting, m_skinningBuffer);
        }

        // A pixel is lit in the coordinates of the camera: back into the world (the inverse of the view), into the clip
        // space of the light, then from -1..1 into the 0..1 of the texture (times a half, plus a half; applied from right
        // to left).
        const glm::mat4 toTexture =
            glm::translate(glm::mat4(1.0f), glm::vec3(0.5f)) * glm::scale(glm::mat4(1.0f), glm::vec3(0.5f));
        lighting.shadowMap = &m_shadowMap;
        lighting.viewToShadow = toTexture * shadowMatrix * glm::inverse(view.viewMatrix);
        lighting.shadowSoftness = m_renderSettings.shadows.softness;
        return shadowedLight;
    }

    void Application::DrawSunShadowMap(const Renderer::View& view, float interpolationFactor,
                                       Renderer::SceneLighting& lighting)
    {
        const Renderer::ShadowSettings& settings = m_renderSettings.shadows;
        const Renderer::Sun& sun = m_level.GetSun();
        if (!settings.isSunEnabled || sun.intensity <= 0.0f || sun.towardsSun.y <= 0.0f)
            return;

        // The middle of the area in front of the eyes, half its reach ahead along the ground: the area holds what is seen
        // from a few meters behind the eyes (a dog that has run past still throws its shadow into the view) to well in
        // front of them. The way the eyes look comes from the view matrix: its third row is the backward axis of the camera.
        const glm::vec3 backward(view.viewMatrix[0][2], view.viewMatrix[1][2], view.viewMatrix[2][2]);
        glm::vec3 ahead(-backward.x, 0.0f, -backward.z);
        ahead = glm::dot(ahead, ahead) > 1e-6f ? glm::normalize(ahead) : glm::vec3(0.0f);
        const float halfSize = std::clamp(settings.sunHalfSize, 1.0f, 200.0f);
        const int mapSize = std::clamp(settings.sunMapSize, 256, 8192);
        const glm::vec3 center = view.position + ahead * (halfSize * 0.5f);
        const glm::mat4 shadowMatrix = Renderer::CalculateSunShadowMatrix(center, sun.towardsSun, halfSize, mapSize);
        {
            Renderer::GLDebugGroup group("Sun shadow map");
            m_sunShadowMap.Begin(mapSize);
            m_renderStatistics += Renderer::DrawShadowCasters(m_registry, shadowMatrix, center, interpolationFactor,
                                                              m_renderAssets, m_systemShaders, m_renderSettings, lighting,
                                                              m_skinningBuffer, Renderer::ShadowCasters::MovingModels);
        }

        // As for the flashlight (see DrawShadowMap): camera -> world -> the clip space of the sun -> the texture.
        const glm::mat4 toTexture =
            glm::translate(glm::mat4(1.0f), glm::vec3(0.5f)) * glm::scale(glm::mat4(1.0f), glm::vec3(0.5f));
        lighting.sunShadowMap = &m_sunShadowMap;
        lighting.viewToSunShadow = toTexture * shadowMatrix * glm::inverse(view.viewMatrix);
    }

    const Renderer::LevelSunShadow* Application::UpdateLevelSunShadow()
    {
        const Renderer::Sun& sun = m_level.GetSun();
        if (!m_renderSettings.shadows.areLightShaftsEnabled || !m_lightProbes.has_value() || sun.intensity <= 0.0f ||
            sun.towardsSun.y <= 0.0f)
            return nullptr;

        // The level never moves: drawn once, and again when the probes are new or the sun was moved (the Lighting window).
        // The box is the box of the fine probes (the area of the fights), so every point of the fog there has the shadow
        // too: the corner plus its size in texels / scale (texels per meter, see LightProbeVolume).
        if (m_isLevelSunShadowStale || !m_levelSunShadow.IsDrawn() || m_levelSunShadow.GetTowardsSun() != sun.towardsSun)
        {
            Renderer::GLDebugGroup group("Level sun shadow");
            const glm::vec3 boxMinimum = m_lightProbes->corner;
            const glm::vec3 boxMaximum = m_lightProbes->corner + m_lightProbes->fineSize / m_lightProbes->scale;
            m_levelSunShadow.Draw(m_registry, m_renderAssets, m_systemShaders, m_renderSettings, m_skinningBuffer,
                                  sun.towardsSun, boxMinimum, boxMaximum);
            m_isLevelSunShadowStale = false;
        }
        return &m_levelSunShadow;
    }

    void Application::DrawFogWisps(const Renderer::View& view, const Renderer::SceneLighting& lighting)
    {
        PROFILE_ZONE();

        Gameplay::CollectFogWispVolumes(m_gameplay.fogWisps, view.position, m_fogWispVolumes);
        // The size of the scene from its inverse, which the light of the frame carries.
        m_renderStatistics.drawCallCount += m_fogWispRenderer.Draw(
            m_fogWispVolumes, view, m_sceneFramebuffer,
            static_cast<int>(std::lround(1.0f / lighting.inverseScreenSize.x)),
            static_cast<int>(std::lround(1.0f / lighting.inverseScreenSize.y)),
            m_renderAssets.shaders.Get(m_systemShaders.fogWisps), m_renderAssets.textures.Get(m_gameplay.fogWisps.texture),
            lighting.fog, m_gameplay.fogWisps.settings.brightness, lighting.fogVolume, m_windTime);
    }

    void Application::DrawWindLitter(const Renderer::View& view, const Renderer::SceneLighting& lighting,
                                     const glm::mat4* previousViewProjection)
    {
        PROFILE_ZONE();

        m_sprites.Clear();
        Gameplay::AddLitterSprites(m_gameplay.windLitter, view.position, m_sprites);
        Gameplay::AddCrowSprites(m_gameplay.crows, m_sprites);
        Gameplay::AddFlySprites(m_gameplay.flies, view.viewMatrix, m_sprites);
        Gameplay::AddBloodDropSprites(m_gameplay.effects.blood, view.position, m_sprites);
        const glm::mat4 viewProjection = view.projectionMatrix * view.viewMatrix;
        if (previousViewProjection != nullptr)
            m_sceneFramebuffer.BeginColorAndObjectMotion();
        m_renderStatistics.drawCallCount += m_spriteRenderer.Draw(
            m_sprites, view.viewMatrix, view.projectionMatrix, m_renderAssets.textures,
            m_renderAssets.shaders.Get(m_systemShaders.solidSprites), lighting.fog, lighting.cameraHeight,
            lighting.fogVolume, lighting.inverseScreenSize, lighting.probes, lighting.probeSunColor, {},
            previousViewProjection != nullptr ? previousViewProjection : &viewProjection);
        if (previousViewProjection != nullptr)
            m_sceneFramebuffer.EndObjectMotion();
    }

    void Application::DrawEffects(const Renderer::View& view, const Renderer::SceneLighting& lighting)
    {
        PROFILE_ZONE();

        // The see-through things after the solid world: the flames and the particles.
        m_sprites.Clear();
        Gameplay::AddFlameSprites(m_registry, m_gameplay.effects, view.position, m_sprites);
        m_gameplay.effects.particles.AddSprites(m_sprites);
        DrawSeeThroughSprites(view, lighting);
    }

    void Application::DrawMarks(const Renderer::View& view, const Renderer::SceneLighting& lighting)
    {
        PROFILE_ZONE();

        m_sprites.Clear();
        Gameplay::AddDecalSprites(m_gameplay.effects, m_sprites);
        DrawSeeThroughSprites(view, lighting);
    }

    void Application::DrawSeeThroughSprites(const Renderer::View& view, const Renderer::SceneLighting& lighting)
    {
        m_renderStatistics.drawCallCount += m_spriteRenderer.Draw(m_sprites, view.viewMatrix, view.projectionMatrix,
                                                                  m_renderAssets.textures,
                                                                  m_renderAssets.shaders.Get(m_systemShaders.sprites),
                                                                  lighting.fog, lighting.cameraHeight, lighting.fogVolume,
                                                                  lighting.inverseScreenSize, lighting.probes,
                                                                  lighting.probeSunColor);
    }

    void Application::AddDebugLines(float interpolationFactor)
    {
        PROFILE_ZONE();

        World::AddCollisionDebugLines(m_level.GetCollisionBrushes().brushes, m_collisionSettings, m_debugLines);

        Gameplay::AddPlayerDebugBox(m_gameplay, m_registry, interpolationFactor, m_debugLines);
        if (m_collisionSettings.areColliderBoundsVisible)
            Gameplay::AddCharacterDebugBoxes(m_gameplay, m_registry, interpolationFactor, m_debugLines);
        Gameplay::AddWeaponDebugLines(m_gameplay, m_registry, m_debugLines);
        Gameplay::AddAnimatorDebugLines(m_registry, m_renderAssets.models, interpolationFactor, m_debugLines);
        Gameplay::AddMonsterDebugLines(m_gameplay, m_registry, interpolationFactor, m_debugLines);
        Gameplay::AddNavMeshDebugLines(m_gameplay, m_level.GetNavMesh(), m_debugLines);

        if (m_renderSettings.areLightsVisible)
            Renderer::AddLightDebugLines(m_registry, m_debugLines);

        if (m_renderSettings.areWorldAxesVisible)
        {
            constexpr glm::vec3 Origin{0.0f};
            constexpr auto AlwaysVisible = Renderer::DebugLineDepth::AlwaysVisible;
            m_debugLines.AddArrow(Origin, {1.0f, 0.0f, 0.0f}, {1.0f, 0.2f, 0.2f}, AlwaysVisible);
            m_debugLines.AddArrow(Origin, {0.0f, 1.0f, 0.0f}, {0.2f, 1.0f, 0.2f}, AlwaysVisible);
            m_debugLines.AddArrow(Origin, {0.0f, 0.0f, 1.0f}, {0.3f, 0.5f, 1.0f}, AlwaysVisible);
        }
    }

    std::optional<glm::mat4> Application::FindWeaponProjection(float aspectRatio) const
    {
        // As DrawWeaponViewModel decides: a weapon, not lowered out of sight, seen by the player (not the free-fly camera).
        const auto* weaponViewModel = m_registry.try_get<Gameplay::WeaponViewModel>(m_gameplay.player);
        if (!IsInLevel() || weaponViewModel == nullptr || Gameplay::CalculateWeaponLowering(m_gameplay.playerDeath) >= 1.0f ||
            m_gameplay.controlMode != Gameplay::ControlMode::Player)
            return std::nullopt;
        return Renderer::CalculateWeaponViewModelProjection(weaponViewModel->verticalFOV, aspectRatio);
    }

    void Application::DrawWeaponViewModel(float aspectRatio, const Renderer::View& view, float interpolationFactor,
                                          const Renderer::SceneLighting& lighting, bool drawsDepthOnly,
                                          const Renderer::View* depthView, Renderer::ObjectMotion* objectMotion)
    {
        PROFILE_ZONE();

        auto* weaponViewModel = m_registry.try_get<Gameplay::WeaponViewModel>(m_gameplay.player);
        // Dead, the player lowers the weapon out of sight (see PlayerDeath), then it is not drawn at all.
        const float lowering = Gameplay::CalculateWeaponLowering(m_gameplay.playerDeath);
        // No weapon in the hands behind the menu.
        if (!IsInLevel() || weaponViewModel == nullptr || lowering >= 1.0f)
            return;
        // Nor in a picture of the hints it would hide.
        if (m_hintPictures.has_value() && !m_hintPictures->IsDone() && !m_hintPictures->GetScene().isWeaponShown)
            return;
        weaponViewModel->lowered = lowering * m_gameplay.playerDeath.settings.weaponLowerDistance;

        // Seen by the player, the weapon and the hands are drawn over everything relative to the eyes. Seen from the
        // free-fly camera, they are drawn in the world at the eyes of the player, through the camera: to look at how the
        // hands hold the weapon from any side.
        const bool isSeenByPlayer = m_gameplay.controlMode == Gameplay::ControlMode::Player;
        glm::mat4 eyesInWorld(1.0f);
        if (!isSeenByPlayer)
        {
            const Core::Transform body = Core::CalculateDrawnTransform(m_registry, m_gameplay.player, interpolationFactor);
            eyesInWorld = Core::CalculateModelMatrix(
                Gameplay::CalculatePlayerEyeTransform(body, m_registry.get<Gameplay::LookAngles>(m_gameplay.player)));
        }
        const Renderer::View* worldView = isSeenByPlayer ? nullptr : &view;
        if ((drawsDepthOnly || objectMotion != nullptr) && !isSeenByPlayer)
            return;
        // Seen through depthView (the shadow map of the weapon), the weapon stays where it is relative to the eyes.
        if (depthView != nullptr)
            worldView = depthView;

        // The parts that move with the pump go back along the barrel: the model points along -Z, so back is +Z.
        std::vector<Renderer::ModelPartOffset> partOffsets;
        for (const std::string& partName : weaponViewModel->pump.partNames)
            partOffsets.push_back({.partName = partName, .offset = {0.0f, 0.0f, weaponViewModel->pump.travel}});

        m_renderStatistics += Renderer::DrawWeaponViewModel(
            weaponViewModel->model, eyesInWorld * Gameplay::CalculateWeaponViewModelMatrix(*weaponViewModel),
            weaponViewModel->verticalFOV, aspectRatio, m_renderAssets, weaponViewModel->shaderProgram, m_systemShaders,
            m_renderSettings, lighting, m_skinningBuffer, partOffsets, nullptr, isSeenByPlayer, worldView,
            drawsDepthOnly, drawsDepthOnly ? glm::vec2(0.0f) : m_screenShift, objectMotion, WeaponMotionKey);

        // The hands, posed for the weapon as it is now and drawn with it (its depth kept, so they hold it, not cover it).
        if (weaponViewModel->hands.isVisible && weaponViewModel->hasHands)
        {
            const Renderer::Model& handsModel = m_renderAssets.models.Get(weaponViewModel->hands.model);
            Gameplay::CalculateWeaponHandsPose(*weaponViewModel, handsModel);
            m_renderStatistics += Renderer::DrawWeaponViewModel(
                weaponViewModel->hands.model,
                eyesInWorld * Gameplay::CalculateWeaponHandsMatrix(*weaponViewModel, handsModel),
                weaponViewModel->verticalFOV, aspectRatio, m_renderAssets, weaponViewModel->shaderProgram, m_systemShaders,
                m_renderSettings, lighting, m_skinningBuffer, {}, &weaponViewModel->hands.pose, false, worldView,
                drawsDepthOnly, drawsDepthOnly ? glm::vec2(0.0f) : m_screenShift, objectMotion, HandsMotionKey);
        }

        if (drawsDepthOnly || objectMotion != nullptr || !isSeenByPlayer)
            return;

        // The muzzle flash and the trail of the axe, drawn with the weapon: with the projection of the weapon, so they sit
        // exactly at the muzzle and behind the blade. Their points are worked out in the space of the eyes and taken into
        // the world (the eyes are the camera here, so the view matrix brings them back to the same place on the screen).
        // The trail is a glint in the eye of the player, not a thing lit by the place: it is divided by the exposure of
        // the frame, so it looks the same everywhere (exposed like the world, its pale color shone in the dark hall,
        // where the eye opens up; lit by the probes, it all but vanished there).
        const glm::mat4 eyesToWorld = glm::inverse(view.viewMatrix);
        const auto toWorld = [&](const glm::vec3& point) { return glm::vec3(eyesToWorld * glm::vec4(point, 1.0f)); };
        const Gameplay::Effects& effects = m_gameplay.effects;
        m_sprites.Clear();
        Gameplay::AddMuzzleFlash(*weaponViewModel, effects, eyesToWorld, m_sprites);
        if (const auto* axe = m_registry.try_get<Gameplay::Axe>(m_gameplay.player); axe != nullptr)
        {
            // A ribbon of quads between the moments of the trail, pale like a glint of the blade in the air, fainter
            // towards the handle (inner) than at the end of the edge.
            const std::vector<Gameplay::AxeTrailPoint> trail = Gameplay::CalculateAxeTrail(*weaponViewModel, *axe);
            const Renderer::TextureHandle white = m_renderAssets.textures.GetBuiltIn(Renderer::BuiltInTexture::White);
            const auto colorAt = [](float opacity) { return glm::vec4(0.85f, 0.85f, 0.8f, opacity); };
            for (std::size_t index = 1; index < trail.size(); ++index)
            {
                const Gameplay::AxeTrailPoint& older = trail[index - 1];
                const Gameplay::AxeTrailPoint& newer = trail[index];
                m_sprites.AddCornerQuad({toWorld(older.inner), toWorld(newer.inner), toWorld(newer.outer),
                                         toWorld(older.outer)},
                                        {colorAt(older.opacity * 0.3f), colorAt(newer.opacity * 0.3f),
                                         colorAt(newer.opacity), colorAt(older.opacity)},
                                        white, Renderer::SpriteBlend::Alpha);
            }
        }
        if (m_sprites.GetSprites().empty())
            return;
        const glm::mat4 projection = Renderer::CalculateWeaponViewModelProjection(weaponViewModel->verticalFOV, aspectRatio);

        // The trail is divided by the exposure. The muzzle flash, light added to the scene, is not (Sprite.frag leaves
        // additive sprites as they are).
        const Renderer::ScreenExposure screenExposure = BindScreenExposure();
        m_renderStatistics.drawCallCount +=
            m_spriteRenderer.Draw(m_sprites, view.viewMatrix, projection, m_renderAssets.textures,
                                  m_renderAssets.shaders.Get(m_systemShaders.sprites), {}, 0.0f, nullptr, glm::vec2(0.0f),
                                  nullptr, glm::vec3(0.0f), screenExposure);
    }

    Renderer::ScreenExposure Application::BindScreenExposure()
    {
        const bool usesEyeAdaptation = m_eyeAdaptation.has_value() && m_renderSettings.eyeAdaptation.isEnabled;
        if (usesEyeAdaptation)
            m_eyeAdaptation->BindState();
        const float exposureStops = m_renderSettings.exposureStops + m_renderSettings.brightnessStops;
        return {.multiplier = std::exp2(exposureStops), .usesEyeAdaptation = usesEyeAdaptation};
    }
}
