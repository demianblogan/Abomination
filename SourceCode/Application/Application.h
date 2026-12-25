#pragma once

#include "Application/BenchmarkRoute.h"
#include "Application/HintPictures.h"
#include "Application/LaunchOptions.h"
#include "Application/MenuAmbience.h"
#include "Application/RenderSweep.h"
#include "Application/ScreenFlow.h"
#include "Audio/AudioEngine.h"
#include "Baking/LightmapBaker.h"
#include "Core/Scene/Transform.h"
#include "Core/Time/Clock.h"
#include "Core/Time/FixedTimestep.h"
#include "Core/Time/FrameLimiter.h"
#include "Gameplay/GameplayState.h"
#include "Input/ActionStates.h"
#include "Input/InputBindings.h"
#include "Input/InputDevices.h"
#include "Platform/SDLLibrary.h"
#include "Platform/Window.h"
#include "Renderer/AmbientOcclusion.h"
#include "Renderer/Assets/RenderAssets.h"
#include "Renderer/Camera/View.h"
#include "Renderer/Bloom.h"
#include "Renderer/MotionBlur.h"
#include "Renderer/SunShafts.h"
#include "Renderer/Fsr3.h"
#include "Renderer/TemporalAntiAliasing.h"
#include "Renderer/Clouds.h"
#include "Renderer/Debug/DebugLineRenderer.h"
#include "Renderer/Debug/DebugLines.h"
#include "Renderer/EyeAdaptation.h"
#include "Renderer/FireBuffer.h"
#include "Renderer/LightBuffer.h"
#include "Renderer/FogVolume.h"
#include "Renderer/LevelSunShadow.h"
#include "Renderer/LightProbeVolume.h"
#include "Renderer/OpenGL/GLTexture.h"
#include "Renderer/OpenGL/GPUFrameTimer.h"
#include "Renderer/ReflectionProbes.h"
#include "Renderer/Water.h"
#include "Renderer/RenderSettings.h"
#include "Renderer/RenderSystem.h"
#include "Renderer/SceneFramebuffer.h"
#include "Renderer/ScreenReflections.h"
#include "Renderer/ShadowMap.h"
#include "Renderer/SkinningBuffer.h"
#include "Renderer/FogWispRenderer.h"
#include "Renderer/Sprites/SpriteBatch.h"
#include "Renderer/Sprites/SpriteRenderer.h"
#include "Renderer/LoadingFillRenderer.h"
#include "Renderer/MenuSceneRenderer.h"
#include "Renderer/PauseBackdrop.h"
#include "Renderer/WeaponWheelRenderer.h"
#include "UI/DebugOverlay.h"
#include "UI/GameOptions.h"
#include "UI/GameUI.h"
#include "World/CollisionDebug.h"
#include "World/Episode.h"
#include "World/Level.h"

#include <entt/entt.hpp>
#include <glm/vec2.hpp>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <functional>
#include <future>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace Abomination::Core
{
    class FrameStatistics;
    class LogHistory;
    class SettingsFile;
}

namespace Abomination::World
{
    struct MapData;
}

namespace Abomination
{
    // The top-level object of the game: creates the platform objects and runs the main loop.
    // Lives in the root namespace as the only exception to the "namespace per module" rule,
    // because Abomination::Application::Application would repeat the same word twice.
    class Application
    {
    public:
        // assetsDirectory: the folder with the game files (fonts, shaders, textures), normally next to the executable.
        // logHistory: the last messages of the log (see Core::LogHistory), shown by the in-game console; it must outlive
        // the application.
        // options: what the command line asks for (the benchmark).
        [[nodiscard]] static std::expected<Application, std::string> Create(const std::filesystem::path& assetsDirectory,
                                                                            Core::LogHistory& logHistory,
                                                                            const LaunchOptions& options);

        // Runs the main loop until the window is closed. Returns the exit code of the process.
        [[nodiscard]] int Run();

    private:
        // map: the parsed start map, whose entities the constructor creates. assetsDirectory is kept for loading maps later.
        Application(Platform::SDLLibrary SDLLibrary, Platform::Window window, Audio::AudioEngine audio,
                    Renderer::RenderAssets renderAssets, const World::MapData& map, UI::DebugOverlay debugOverlay,
                    UI::GameUI gameUI, std::filesystem::path assetsDirectory, Core::LogHistory& logHistory,
                    const LaunchOptions& options);

        // The two kinds of updates of the main loop, named like in Unity:
        //   Update()      - once per frame: what must react immediately and does not depend on time
        //                   (debug overlay toggle, mouse capture, turning the camera with the mouse);
        //   FixedUpdate() - once per simulation tick, 0, 1 or several times per frame: everything that moves the world
        //                   forward in time. Always called with the same tickDuration (see Core::FixedTimestep),
        //                   so the result does not depend on the frame rate.
        void Update();
        void FixedUpdate(float tickDuration);

        // The screens of the game, at the start of Update: the fades go on, a screen that has just begun is prepared, a
        // choice of the main menu is followed.
        void UpdateScreens();
        [[nodiscard]] bool IsInLevel() const noexcept;

        // Pauses the game in the level (Esc, the window losing the focus) or goes on with it: no ticks, the sounds of the
        // game stand still, the mouse is free, the pause menu over the level standing still (see Renderer::PauseBackdrop).
        void SetPaused(bool isPaused);
        // Opens the letter of this level over the stopped game (see UI::LettersMenu), as the hint of a letter found offers;
        // closing it goes on with the game (SetPaused(false)). Nothing, with a warning, if the level has no letter written.
        void OpenFoundLetter();
        // Opens the journal of the letters found so far, the same way.
        void OpenLettersJournal();
        // The text of the letter of a level of an episode (from 0); empty, with a warning, if it is not written.
        [[nodiscard]] std::optional<std::string> ReadLetter(const World::Episode& episode, std::size_t level) const;
        // The place of a level in the story; empty for one that is not a part of it (the test rooms, the menu).
        [[nodiscard]] std::optional<Gameplay::StoryLevel> FindStoryLevel(std::string_view levelPath) const;
        // The part of both: the game stands still or goes on, whatever is shown over it.
        void StopGame(bool isStopped);

        // The button of an action on the device in use, for a hint on the screen.
        [[nodiscard]] UI::ButtonPrompt DescribePrompt(Input::Action action) const;

        // Once per frame after the ticks: what only moves the picture (the view, the weapon in the hands, the animated
        // models, the shells and gibs), so it is as smooth as the view. deltaTime: the length of the frame (seconds).
        void UpdateVisuals(float deltaTime);

        // What the wind carries around the eyes (the wisps of fog, the leaves, the crows), in the level and in the scene
        // of the main menu.
        void UpdateWindEffects(float deltaTime);

        // Hot reload of shaders (Debug builds): every ShaderCheckInterval seconds, the programs whose files changed are
        // compiled again (see Renderer::ShaderStore::ReloadChangedPrograms). deltaTime: the length of the frame (seconds).
        void ReloadChangedShaders(float deltaTime);

        // Reads the map of the level (m_levelPath) again and replaces the loaded level with it: the old entities and Level
        // assets are removed, the new ones created. The camera stays where it is. If the map cannot be read, the old level
        // stays and the result is false. reportProgress, if given, hears how much is done (0..1) after every step of the
        // loading (see LoadLevelOnLoadingScreen).
        bool ReloadLevel(const std::function<void(float)>& reportProgress = nullptr);

        // The level as it was at its start, without reading anything again (RESTART, a restart after death): the
        // monsters made anew at their starts, the traces of the fight cleared (the marks on the walls, the particles, the
        // shells, the gibs), the sounds stopped, the player at the start with full health and the shells of the start. Only
        // what changes in play is reset: the level itself (its mesh, collision, navigation, lightmap) never changes. Anything
        // new that changes in play (pickups, doors) must be reset here too. Done at full black (see m_isLevelResetPending).
        void ResetLevel();
        // Starts the way to the level from the start: the screen goes black, the level is reset, the screen comes back.
        void RestartLevel();
        // The scene of the main menu in place of the level, on the way back to the menu (RETURN TO MAIN MENU), at full
        // black: every sound stopped, the level unloaded and the scene loaded; the next frame counts no time.
        void LoadMenuScene();
        // The sound behind the main menu: its theme and the sounds of the place (the wind, now and then a fly or a crow, see
        // MenuAmbience). They play from the splash on and in the main menu, and fade out as the screen goes black towards
        // the loading of a level (or the end of the game); a level has none of them. Once per frame.
        void UpdateMenuBackground();
        // Plays the sounds the menus asked for this frame (see UI::MenuSound); a step through a menu and a press
        // of A also tick in the gamepad.
        void PlayMenuSounds();

        // The levels of the episodes (see World::Episode):
        //   ChangeLevel    - loads another map, puts the player at its start and takes the grade of its episode;
        //   FindEpisode    - the episode a level belongs to; nullptr for a map of no episode;
        //   LoadColorGrade - the grade of the episode of the level, neutral without one.
        void ChangeLevel(const std::string& levelPath, const std::function<void(float)>& reportProgress = nullptr);
        [[nodiscard]] const World::Episode* FindEpisode(std::string_view levelPath) const;
        void LoadColorGrade();

        // The lightmap of the level (see Documentation/ARCHITECTURE.md, section 6, lightmaps):
        //   LoadLevelLightmap   - after a level is created: reads the lightmap saved next to its map, if it was baked from
        //                         this very map (see Baking::LoadLightmap), or leaves the level without one;
        //   UpdateLightmapBake  - once per frame: starts or cancels a bake the Lighting window asked for, and when a bake is
        //                       done, saves it and lights the level with it;
        //   CollectBakeScene    - what a bake needs, from the level and its static lights.
        //   ReadLevelFiles      - the bytes of a map and of its lightmap, for LoadLevelLightmap; in a thread of its own,
        //                         while the level is built (the lightmap is some 160 MB, half a second to read).
        struct LevelFiles
        {
            std::expected<std::vector<std::byte>, std::string> map;
            std::expected<std::vector<std::byte>, std::string> lightmap;
        };
        [[nodiscard]] static LevelFiles ReadLevelFiles(const std::filesystem::path& mapPath);
        void LoadLevelLightmap(std::future<LevelFiles> files, const std::function<void(float)>& reportProgress = nullptr);

        // Whether a wall of the level stands between from and to (world positions, game meters): a model and a lamp
        // (see Renderer::SceneLighting::isLightBlocked). A ray through the brushes that stop shots (light goes through
        // clip); one that starts inside a brush is not blocked (a model sunk into the ground), nor one that stops within
        // LampClearance of the lamp (a lantern on a bracket touches its wall). The lamps and most models stand still, so
        // every answer is kept (m_lightBlockedCache), by both ends rounded to 10 cm: a frame asks about a few hundred
        // pairs, nearly all known; a moving dog or the player asks again only every 10 cm (a trace costs about 10 us).
        bool IsLightBlocked(const glm::vec3& from, const glm::vec3& to);
        void UpdateLightmapBake();
        [[nodiscard]] Baking::BakeScene CollectBakeScene() const;

        // The reflection probes of the level (see Renderer::ReflectionProbes):
        //   CreateReflectionProbes  - with the lightmap of a level: makes room for its probes, captured later;
        //   UpdateReflectionProbes  - once per frame, before the scene: sees the world from every probe when they are
        //                             stale (a new level or lightmap) and the clouds have filled the sky; the probes for
        //                             the frame, or nullptr without them (none, off, not captured yet).
        void CreateReflectionProbes();
        [[nodiscard]] const Renderer::ReflectionProbes* UpdateReflectionProbes(const Renderer::SceneLighting& frameLighting,
                                                                               bool hasClouds, float interpolationFactor);

        // F3: where the player stands and looks, as the --start of the command line, into the log and the clipboard.
        void CopyPlayerPlace();

        // The creatures mirrored in the puddles for this frame, before the scene (see Renderer::PuddleMirror): their picture is
        // drawn and given to lighting with the spheres around them. Nothing is drawn while no puddle in view shows one.
        void DrawCreatureReflections(const Renderer::View& view, Renderer::SceneLighting& lighting,
                                     float interpolationFactor, int sceneWidth, int sceneHeight);

        // The world mirrored in the water for this frame (see Renderer::PlanarReflection), before the scene: the picture,
        // or nullptr when it is not drawn (switched off, no water, the eyes under it, no water seen in the last frames).
        [[nodiscard]] const Renderer::PlanarReflection* DrawWaterReflection(const Renderer::View& view,
                                                                            const Renderer::SceneLighting& frameLighting,
                                                                            bool hasClouds, float interpolationFactor,
                                                                            int sceneWidth, int sceneHeight);

        // The options of the player (see UI::GameOptions), in Options.settings in their own folder:
        //   LoadGameOptions  - at the start: reads them and applies them;
        //   ApplyGameOptions - puts them into the window, the frame limiter, the picture and the interface;
        //   ApplyFieldOfView - the field of view of the options on the player's eyes;
        //   SaveGameOptions  - writes them (SAVE in the menu, Alt+Enter);
        //   UpdateOptions    - once per frame in the menu: applies what the menu changed, saves when it asks;
        //   UpdateFPSCounter - once per frame: counts the frames of the last second for SHOW FPS.
        void LoadGameOptions();
        void ApplyGameOptions(const UI::GameOptions& options);
        void ApplyFieldOfView();

        // The options of the Gameplay page: the view, the weapon in the hands and the HUD.
        void ApplyGameplayOptions(const UI::GameplayOptions& options);

        // KEY BINDINGS of the menu waiting for a key: the key or the button of the mouse pressed, or Esc.
        void TakeBindingInput();

        // The movement of the mouse of this frame as the options shape it: smoothed, inverted, faster or slower.
        [[nodiscard]] glm::vec2 ShapeMouseMovement(glm::vec2 movement);
        // The turn of the view by the stick as the options shape it: inverted, faster or slower.
        [[nodiscard]] glm::vec2 ShapeStickTurn(glm::vec2 turn) const;
        void ApplyGamepadOptions(const UI::GamepadOptions& options);
        void SaveGameOptions() const;
        void UpdateOptions();
        void UpdateFPSCounter();

        // The settings files (see Core::SettingsFile), relative paths in the assets folder:
        //   LoadSettings          - in the constructor, once the player is there: the graphics, the color grade of the
        //                           episode, the player, the enemies and the world;
        //   ReadSettingsFile      - sets the bound variables from a file; a file that is not required may be missing;
        //   SaveRequestedSettings - once per frame: writes the files the Save buttons of the overlay asked for;
        //   SaveSettingsFile      - writes the bound variables into every save folder;
        //   GetSaveFolders        - where saved files go (the lightmap too): the assets the game reads, and the Assets
        //                           folder of the repository when the game runs from a copy of them.
        void LoadSettings();
        void ReadSettingsFile(const Core::SettingsFile& file, const std::string& path, bool isRequired) const;
        void SaveRequestedSettings();

        // Once per frame: the motors of the gamepad follow what happened to the player (see Gameplay::Vibration).
        void UpdateGamepadVibration();
        void SaveSettingsFile(const Core::SettingsFile& file, const std::string& path) const;
        // Writes the text of a file (path relative to the assets folder) into every folder of GetSaveFolders.
        void SaveTextFile(const std::string& text, const std::string& path) const;
        // The volumes of the sounds tuned by ear (see Audio::SoundTuning), from their file, before any sound is loaded.
        void LoadSoundTuning();
        [[nodiscard]] std::vector<std::filesystem::path> GetSaveFolders() const;

        // Draws the frame (the game, then the debug overlay on top) and shows it on the screen.
        // frameStatistics: the numbers for the overlay; deltaTime: the length of the frame (seconds), for the HUD.
        void Render(const Core::FrameStatistics& frameStatistics, float deltaTime);

        // The steps of Render():
        //   DrawScene     - the scene of the level or of the main menu, drawn and put onto the screen (Present), at the
        //                   render scale; Render then draws the interface over it;
        //   DrawShadowMap - the shadow map of the light that throws shadows (the flashlight), if one shines: returns that
        //                   light (entt::null for none) and puts its map into lighting;
        //   DrawSunShadowMap - the shadow map of the sun of what moves (the dogs, the bodies) in front of the eyes, into
        //                      lighting;
        //   UpdateLevelSunShadow - the shadow of the sun of the whole level for the beams in the fog, drawn again only when
        //                          the probes or the sun change; returns it (nullptr: no beams);
        //   DrawWindLitter - the leaves in the wind, the crows and the drops of blood, solid; with previousViewProjection
        //                    (the camera of the frame before) also how they moved on the screen, for TAA and FSR 3;
        //   DrawFogWisps  - the wisps of fog over the ground, over everything solid;
        //   DrawMarks     - the marks on the walls and the stains of blood, before the wisps, which lie over them too;
        //   DrawEffects   - the flames and the particles, over the wisps; both with DrawSeeThroughSprites, which draws
        //                   m_sprites through the view;
        //   AddDebugLines - the lines of the debug tools of this frame (collision, characters, pellets, world axes);
        //   DrawWeaponViewModel - the weapon in the hands with the hands and its muzzle flash, over everything (in the world
        //                         when the free-fly camera looks at the player); drawsDepthOnly only the depth of the
        //                         weapon and the hands, for their ambient occlusion, or seen through depthView (their
        //                         shadow map);
        //   FindWeaponProjection - the projection the weapon is drawn with in front of the eyes this frame; none when the
        //                          weapon is not drawn there (lowered out of sight, the free-fly camera).
        void DrawScene(int widthInPixels, int heightInPixels, float deltaTime);
        entt::entity DrawShadowMap(const Renderer::View& view, float interpolationFactor, Renderer::SceneLighting& lighting);
        void DrawSunShadowMap(const Renderer::View& view, float interpolationFactor, Renderer::SceneLighting& lighting);
        [[nodiscard]] const Renderer::LevelSunShadow* UpdateLevelSunShadow();
        void DrawWindLitter(const Renderer::View& view, const Renderer::SceneLighting& lighting,
                            const glm::mat4* previousViewProjection);
        void DrawFogWisps(const Renderer::View& view, const Renderer::SceneLighting& lighting);
        void DrawMarks(const Renderer::View& view, const Renderer::SceneLighting& lighting);
        void DrawEffects(const Renderer::View& view, const Renderer::SceneLighting& lighting);
        void DrawSeeThroughSprites(const Renderer::View& view, const Renderer::SceneLighting& lighting);

        // The exposure Present will use (see SceneFramebuffer::Present), for what is divided by it to look the same on the
        // screen however bright the frame is; binds the buffer of eye adaptation it is read from.
        [[nodiscard]] Renderer::ScreenExposure BindScreenExposure();
        void AddDebugLines(float interpolationFactor);
        void DrawWeaponViewModel(float aspectRatio, const Renderer::View& view, float interpolationFactor,
                                 const Renderer::SceneLighting& lighting, bool drawsDepthOnly = false,
                                 const Renderer::View* depthView = nullptr, Renderer::ObjectMotion* objectMotion = nullptr);
        [[nodiscard]] std::optional<glm::mat4> FindWeaponProjection(float aspectRatio) const;

        // The only frame drawn while the lightmap bakes: a dark screen with the progress of the bake (see Run).
        void RenderBakeScreen();

        // The loading screen (see UI::LoadingScreen):
        //   DescribeLoadingLevel      - what it shows of a level: its number in its episode, its name, its picture
        //                               (UI/Images/Loading/<map name>.png, if there is one) and the bars of the episode;
        //   LoadLevelOnLoadingScreen  - loads the level, drawing the screen between the steps of the loading;
        //   RenderLoadingScreen       - the only frame drawn on that screen: the interface and the fill of the groove,
        //                               no scene (the level is not there yet, or not seen), under the black of darkness.
        [[nodiscard]] UI::LoadingLevel DescribeLoadingLevel(std::string_view levelPath) const;
        void LoadLevelOnLoadingScreen(const std::string& levelPath);
        void RenderLoadingScreen(float darkness);

        // Saves the frame drawn so far (before the buffers are swapped) as BenchmarkScreenshotFileName next to the executable.
        void SaveBenchmarkScreenshot();

        // Saves the frame drawn so far (the scene, before the interface) as the scene of the menu, and closes the game.
        void SaveMenuSceneScreenshot();

        // Saves the frame drawn so far as the next one of the recording (see LaunchOptions::recordedSeconds), and closes the
        // game after the last.
        void SaveRecordingFrame();

        // After every frame of a sweep (--sweep): counts the frame, and once all steps are measured writes the report
        // (RenderSweepFileName next to the executable) and closes the game.
        void UpdateRenderSweep(float deltaTime);

        // The pictures of the hints (--hint-pictures, see HintPictures.h): before the frame it puts the player and the dog of
        // a new scene in their places, lands the blow and applies the options of a new picture; after the frame is drawn
        // it saves the picture that is due and goes on, and closes the game after the last.
        void PrepareHintPicture();
        void FinishHintPicture();

        // How fast the game runs against real time: 1 as usual, slower with the weapon wheel open.
        [[nodiscard]] float GetGameTimeScale() const;

        // Draws the ring of the weapon wheel of the player over the picture of the game, while it is open.
        void DrawWeaponWheel(glm::vec2 viewportSize);

        // After every frame of the benchmark route (--route): measures the frame (not while the route warms up), and once
        // the route is walked writes the report (RouteReportFileName next to the executable) and closes the game.
        void UpdateRoute(float deltaTime);

        // Members are destroyed in reverse order of declaration: the overlay and the assets first (they use OpenGL),
        // then the window, then SDL, which the window needs.
        Platform::SDLLibrary m_SDLLibrary;
        Platform::Window m_window;

        // The sound card, the loaded sounds and the voices that play them.
        Audio::AudioEngine m_audio;

        // The sounds of the menus, loaded for the whole game (see PlayMenuSounds): another item selected, an item pressed
        // (lower: going back), a value changed (lower: to the left).
        struct MenuSounds
        {
            Audio::SoundEventHandle move;
            Audio::SoundEventHandle press;
            Audio::SoundEventHandle change;
            Audio::SoundEventHandle paper;
            // The sounds of the place behind the main menu, over the wind (see MenuAmbience).
            Audio::SoundEventHandle fly;
            Audio::SoundEventHandle crow;
        };
        MenuSounds m_menuSounds;

        // The last sound of a kind that comes in quick runs (moving between items under a fast mouse, a slider dragged):
        // its voice, faded out under the next one, and when it started (see PlayMenuSounds).
        struct QuickMenuSound
        {
            Audio::VoiceId voice;
            Core::Clock::time_point startTime;
        };
        QuickMenuSound m_lastMoveSound;
        QuickMenuSound m_lastChangeSound;
        // Plays a sound of a quick run (see QuickMenuSound), not sooner than MenuQuickSoundSpacing after the last one.
        void PlayQuickMenuSound(QuickMenuSound& last, Audio::SoundEventHandle sound, float pitch);

        // Every graphics asset of the game, loaded once.
        Renderer::RenderAssets m_renderAssets;

        // Shaders the renderer uses on its own (the wireframe, the debug lines), loaded once in the constructor.
        Renderer::SystemShaders m_systemShaders;

        // How the scene is drawn (changed in the Graphics windows of the overlay) and what the last frame cost (shown there).
        Renderer::RenderSettings m_renderSettings;
        Renderer::RenderStatistics m_renderStatistics;

        // Lines any code can add during a frame for debugging; drawn over the scene and cleared at the end of Render().
        Renderer::DebugLines m_debugLines;
        Renderer::DebugLineRenderer m_debugLineRenderer;

        // The sprites of a frame (particles, marks, the muzzle flash) and what draws them.
        Renderer::SpriteBatch m_sprites;
        Renderer::SpriteRenderer m_spriteRenderer;

        // The wisps of fog of a frame, the farthest first, and what draws them.
        std::vector<Renderer::FogWispVolume> m_fogWispVolumes;
        Renderer::FogWispRenderer m_fogWispRenderer;
        Renderer::WeaponWheelRenderer m_weaponWheelRenderer;

        // The scene behind the main menu: its title, the fog behind its items, and what it keeps while it stands still.
        Renderer::MenuSceneRenderer m_menuSceneRenderer;
        Renderer::LoadingFillRenderer m_loadingFillRenderer;

        // The level behind the pause menu, kept from the moment the game was paused.
        Renderer::PauseBackdrop m_pauseBackdrop;

        // The joint matrices of the skinned mesh being drawn (characters bent by their skeletons).
        Renderer::SkinningBuffer m_skinningBuffer;

        // The lights of the level seen by the camera of the frame, read by the Lit shader.
        Renderer::LightBuffer m_lightBuffer;

        // The shadows of the flashlight, drawn every frame it shines (see Renderer/ShadowMap.h).
        Renderer::ShadowMap m_shadowMap;

        // The shadows of the sun of what moves, drawn every frame (see Renderer::CalculateSunShadowMatrix).
        Renderer::ShadowMap m_sunShadowMap;

        // The shadow of the sun of the whole level, for the beams in the fog (see Renderer::LevelSunShadow), and whether it
        // must be drawn again: the probes, whose box it covers, were loaded or baked anew.
        Renderer::LevelSunShadow m_levelSunShadow;
        bool m_isLevelSunShadowStale = true;

        // The reflection probes of the level (nothing if it has none or the filter shader could not be compiled), whether
        // they must see the world again, and the frames to wait first: the clouds fill the sky over a few frames (a part
        // of their map every frame, see Renderer::Clouds), and a probe captured at once would reflect a sky without them.
        std::optional<Renderer::ReflectionProbes> m_reflectionProbes;

        // Draws the water of the level over the world and the sky (see Renderer::WaterRenderer).
        Renderer::WaterRenderer m_waterRenderer;
        Renderer::PlanarReflection m_waterReflection;

        // The creatures in the puddles, and the spheres around them (kept for their memory).
        Renderer::PlanarReflection m_creatureReflection;
        std::vector<glm::vec4> m_mirroredCreatures;
        bool m_areReflectionsStale = true;
        int m_reflectionCaptureDelay = 0;

        // How the fires of the level flicker this frame, read by the Lit shader on the faces with a lightmap.
        Renderer::FireBuffer m_fireBuffer;

        // The HDR framebuffer the 3D scene is drawn into before it goes onto the screen.
        Renderer::SceneFramebuffer m_sceneFramebuffer;

        // The folder with the game files, for loading maps after startup.
        std::filesystem::path m_assetsDirectory;

        // The Assets folder of the repository, if this build was made from one (see LaunchOptions::projectAssetsDirectory).
        std::filesystem::path m_projectAssetsDirectory;

        // Not owned: main() owns the history and keeps it alive longer than the application. A pointer, not a reference,
        // so Application stays movable.
        Core::LogHistory* m_logHistory = nullptr;

        // The loaded level (its statistics are shown in the Debug views window).
        World::Level m_level;

        // The map of the level, relative to the assets (the start map first), and the episodes it is chosen from.
        std::string m_levelPath;
        std::vector<World::Episode> m_episodes;

        // Set by the Levels menu: the map to load, empty for none, and a restart of this level.
        std::string m_requestedLevelPath;
        bool m_isLevelRestartRequested = false;

        // RESTART or a restart after death: the level is reset when the screen is black (see RestartLevel).
        bool m_isLevelResetPending = false;

        // Set by the Reload button of the Debug views window; the level is reloaded at the start of the next frame, not in the
        // middle of drawing the overlay.
        bool m_isLevelReloadRequested = false;

        // Set by the Save buttons of the overlay; the files are written at the start of the next frame.
        UI::SaveRequests m_saveRequests;

        // The baked light of the level, the light of its fires and its probes in video memory (nothing until they are
        // loaded or baked), the bytes of its map and the signature of the running bake (see
        // Baking::CalculateLightmapSignature), the bake running in the background and what the Lighting window shows.
        std::optional<Renderer::GLTexture> m_lightmapTexture;
        std::optional<Renderer::GLTexture> m_fireLightmapTexture;
        std::optional<Renderer::LightProbeVolume> m_lightProbes;

        // The color of the fog in front of every pixel, lit by the probes (see Renderer::FogVolume); nothing if its shader
        // could not be compiled.
        std::optional<Renderer::FogVolume> m_fogVolume;
        std::optional<Renderer::SunShafts> m_sunShafts;

        // The volumetric clouds of the sky, a part of their map computed every frame (see Renderer::Clouds); nothing if
        // their shader could not be compiled (a clear sky).
        std::optional<Renderer::Clouds> m_clouds;

        // The darkening of corners for the light from everywhere, computed every frame (see Renderer::AmbientOcclusion);
        // nothing if its shaders could not be compiled.
        std::optional<Renderer::AmbientOcclusion> m_ambientOcclusion;
        // The ambient occlusion of the weapon in the hands and the hands (see Render).
        std::optional<Renderer::AmbientOcclusion> m_weaponAmbientOcclusion;
        // The shadow map of the weapon in the hands and the hands, and the light it was drawn for in the last frame
        // (see Renderer/WeaponShadow.h).
        Renderer::ShadowMap m_weaponShadowMap;
        std::optional<int> m_weaponShadowLight;

        // The answers of IsLightBlocked, by both ends rounded; emptied with every level (its walls).
        std::unordered_map<std::uint64_t, bool> m_lightBlockedCache;

        // The exposure that follows the brightness of the frame (see Renderer::EyeAdaptation); nothing if its shaders
        // could not be compiled.
        std::optional<Renderer::EyeAdaptation> m_eyeAdaptation;

        // The glow around bright light (see Renderer::Bloom); none if its shaders failed.
        std::optional<Renderer::Bloom> m_bloom;

        // Camera motion blur (see Renderer::MotionBlur); none if its shader failed.
        std::optional<Renderer::MotionBlur> m_motionBlur;

        // Temporal anti-aliasing, and the shift of the screen of this frame (its jitter; none without it), which the
        // weapon in the hands takes too (see DrawWeaponViewModel).
        std::optional<Renderer::TemporalAntiAliasing> m_temporalAntiAliasing;
        // FSR 3, in place of the TAA resolve while it is carried over (see RenderSettings::isFsr3Enabled), and the frames it
        // has jittered since it was switched on.
        std::optional<Renderer::Fsr3> m_fsr3;
        // Where the moving objects were drawn the frame before, for the motion the depth prepass writes.
        Renderer::ObjectMotion m_objectMotion;
        // The same for the weapon in the hands and the hands, relative to the eyes (see Renderer::DrawWeaponViewModel).
        Renderer::ObjectMotion m_weaponMotion;
        std::uint32_t m_fsr3FrameIndex = 0;
        glm::vec2 m_screenShift{0.0f};

        // The last frame's picture for the reflections in puddles (see Renderer::ScreenReflections).
        Renderer::ScreenReflections m_screenReflections;

        // The color table of the grade of the Renderer settings (see Renderer::BuildColorGradeTable), and the grade it was
        // made from: made again when they differ.
        std::optional<Renderer::GLTexture> m_colorGradeTable;
        Renderer::ColorGrade m_colorGradeOfTable;
        std::vector<std::byte> m_mapFileBytes;
        std::uint64_t m_lightmapSignature = 0;
        Baking::BackgroundBake m_lightmapBake;
        UI::LightmapControls m_lightmapControls;

        // The collision tools of the debug overlay (the Physics tab of the World window).
        World::CollisionDebugSettings m_collisionSettings;

        // All entities of the game and their components. Components hold only handles to assets, never pointers, so they
        // stay valid when Application (and with it m_renderAssets) is moved out of Create().
        entt::registry m_registry;

        // The player, the free-fly camera, who of them is controlled and how they move (see Gameplay::GameplayState).
        Gameplay::GameplayState m_gameplay;

        // Time since the last look for changed shader files (see ReloadChangedShaders).
        float m_secondsSinceShaderCheck = 0.0f;

        // The mouse is in relative mode (see Update).
        bool m_isMouseCaptured = false;

        // The player is controlled and nothing needs the cursor: Fire shoots (see Update).
        bool m_canPlayerShoot = false;

        // The real length of this frame (seconds), not slowed by GetGameTimeScale: for what counts real time in Update.
        float m_frameDeltaTime = 0.0f;
        // A frame spent loading at full black (the scene of the menu, see UpdateScreens): the next frame counts no time,
        // so the screen fades in from its start, not from halfway (a frame counts up to 0.25 s, half of the fade).
        bool m_isFrameTimeSkipped = false;

        // The options of the player as they are applied now.
        UI::GameOptions m_options;
        bool m_areOptionsApplied = false;

        // SHOW FPS: the frames counted since the last whole second, and how long that has been (seconds).
        int m_countedFrames = 0;
        float m_countedTime = 0.0f;

        // The screen of the game (the splash, the main menu, the loading or the level) and the fades between them. The
        // level runs only on its own screen; in the menu it stands still behind it.
        ScreenFlow m_screenFlow{GameScreen::Splash};

        // The loading screen: when it began (its fill moves by the real time since), how much of the level has loaded
        // (0..1), and whether it is ready (then a key goes on into the level).
        Core::TimePoint m_loadingScreenStart{};
        float m_loadingProgress = 0.0f;
        bool m_isLevelLoaded = false;

        // The game in the level is paused (see SetPaused).
        bool m_isPaused = false;

        // QUIT was chosen in the menu: the seconds the screen has been going black since (see QuitFadeDuration).
        std::optional<float> m_quitTime;

        // The theme and the wind of the main menu were started and not faded out since (see UpdateMenuBackground); when
        // the fly and the crow sound over them.
        bool m_isMenuBackgroundPlaying = false;
        // The wind of the level plays.
        bool m_isLevelWindPlaying = false;
        MenuAmbience m_menuAmbience{std::random_device{}()};

        UI::DebugOverlay m_debugOverlay;

        // The game interface (the HUD, later the menus), drawn over the game and under the debug overlay. Declared after the
        // window, so it is destroyed first, while the OpenGL context still exists.
        UI::GameUI m_gameUI;

        // State of the keyboard, the mouse and the gamepad for the current frame: the window fills it, the game reads it.
        Input::InputDevices m_inputDevices;

        // Which keys and buttons trigger which actions, and the state of every action for the current frame.
        Input::InputBindings m_inputBindings = Input::InputBindings::CreateDefault();
        // The movement of the mouse of the frame before, for the smoothing (see ShapeMouseMovement).
        glm::vec2 m_previousMouseMovement{0.0f};

        // Seconds until the right stick of the gamepad turns the view again after the weapon wheel.
        float m_stickLookPause = 0.0f;
        Input::ActionStates m_actionStates;

        // Keeps the frame rate at or below the limit chosen in the debug overlay (no limit by default).
        Core::FrameLimiter m_frameLimiter;

        // How many times per second the simulation runs. 60 is enough for a single-player game; it is one constant,
        // so it can be raised later (120) if movement or physics ever needs finer steps.
        static constexpr int SimulationTicksPerSecond = 60;

        // Splits the time of every frame into simulation ticks of 1 / SimulationTicksPerSecond seconds.
        Core::FixedTimestep m_fixedTimestep{SimulationTicksPerSecond};

        // In a benchmark (--benchmark), the ticks left until the game closes itself; empty in a normal game.
        std::optional<int> m_benchmarkTicksLeft;

        // The seconds the wind of the grass has blown (see Renderer::SceneLighting::windTime).
        float m_windTime = 0.0f;

        // Started with --bake: the bake starts at once, and the game closes once its lightmap is saved.
        bool m_isBakeRun = false;

        // Set halfway through the benchmark: the next frame is saved (see SaveBenchmarkScreenshot).
        bool m_isBenchmarkScreenshotDue = false;

        // --screenshot: the scene of the menu is saved once it has been seen for ScreenshotDelay (see LaunchOptions).
        bool m_isScreenshotRun = false;

        // --record: the frames still to be saved, how many are saved already, and the ones being written to disk.
        int m_recordingFramesLeft = 0;
        int m_recordedFrameCount = 0;
        std::vector<std::future<void>> m_recordingWrites;

        // Started with --sweep: the steps of the render sweep, and the timer of the GPU it measures frames with.
        std::optional<RenderSweep> m_renderSweep;
        std::optional<Renderer::GPUFrameTimer> m_GPUFrameTimer;

        // Started with --route: the route the player walks and the frames measured on it (the GPU by m_GPUFrameTimer).
        std::optional<BenchmarkRoute> m_route;
        RouteMeasurement m_routeMeasurement;

        // Started with --hint-pictures: which scene and picture it is, and the options the game started with.
        std::optional<HintPictureRun> m_hintPictures;
        UI::GameOptions m_hintPictureOptions;
        // How much fog and litter the wind carries and how many drops of blood a hit throws, for the scenes after one
        // without them (see HintScene::isWindSeen, HintMoment::Shot).
        int m_hintFogWispCount = 0;
        int m_hintBloodCount = 0;
        int m_hintLitterCount = 0;
        // The older part of a torn picture (see HintPicture::isTorn).
        Core::Image m_hintOlderFrame;
        // With --start: from there instead of the places of the scenes, the whole screen, to look for a place.
        std::optional<std::array<double, 5>> m_hintTrialPlace;
    };
}
