#include "UI/DebugOverlay.h"

#include "Core/Profiling/ProfileZone.h"
#include "Core/Time/FrameLimiter.h"
#include "Gameplay/GameplayState.h"
#include "Platform/Window.h"
#include "Renderer/Assets/RenderAssets.h"
#include "Renderer/OpenGL/OpenGLLoader.h"
#include "UI/Windows/AnimationWindow.h"
#include "UI/Windows/EnemiesWindow.h"
#include "UI/Windows/PlayerWindow.h"
#include "UI/Windows/ControlsWindow.h"
#include "UI/Windows/GraphicsWindows.h"
#include "World/Episode.h"
#include "UI/Windows/WorldWindow.h"
#include "UI/UIScale.h"

#include <imgui.h>

#include <array>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace Abomination::UI
{
    namespace
    {
        // The files of the overlay, relative to the folders given to Create().
        constexpr std::string_view FontFileName = "Fonts/JetBrainsMonoRegular.ttf";
        constexpr std::string_view SettingsFileName = "DebugOverlay.ini";

        // Height of all overlay text in pixels. Widgets that contain text (buttons, fields, headers, menu items) grow with
        // it; sizes given in pixels (the graph width, the first size of a window) stay as they are.
        // The game interface (menus, HUD) will have its own fonts.
        constexpr float FontSize = 18.0f;

        // The limits offered in Display > FPS limit; 0 means no limit. They are chosen for testing, not for
        // players: with the simulation running at 60 ticks per second,
        //   15, 30 - a slow computer: 4 and 2 ticks in every frame;
        //   60     - exactly 1 tick in every frame;
        //   120    - an even pattern: 0, 1, 0, 1 ticks per frame;
        //   144    - an uneven pattern (0, 0, 1, 0, 1, ...), where movement stutters without interpolation;
        //   240    - common fast monitors, many frames without a tick.
        constexpr std::array FPSLimits{0, 15, 30, 60, 120, 144, 240};

        // The UI scales offered in Display > UI scale. They multiply the display scale of Windows: for a screen
        // whose Windows setting does not match how far away it is (a 4K TV at 100%, seen from the sofa).
        constexpr std::array UserUIScales{0.75f, 1.0f, 1.25f, 1.5f, 2.0f};
    }

    std::expected<DebugOverlay, std::string> DebugOverlay::Create(const Platform::Window& window,
                                                                  const std::filesystem::path& assetsDirectory,
                                                                  const std::filesystem::path& settingsDirectory)
    {
        // The order matters: the context first, then the backends that register themselves in it.
        std::expected<ImGuiLibrary, std::string> library =
            ImGuiLibrary::Initialize(assetsDirectory / FontFileName, FontSize, settingsDirectory / SettingsFileName);
        if (!library.has_value())
            return std::unexpected(library.error());

        std::expected<Platform::ImGuiPlatformBackend, std::string> platformBackend =
            Platform::ImGuiPlatformBackend::Initialize(window);
        if (!platformBackend.has_value())
            return std::unexpected(platformBackend.error());

        std::expected<Renderer::ImGuiRendererBackend, std::string> rendererBackend =
            Renderer::ImGuiRendererBackend::Initialize();
        if (!rendererBackend.has_value())
            return std::unexpected(rendererBackend.error());

        return DebugOverlay(std::move(*library), std::move(*platformBackend), std::move(*rendererBackend),
                            Renderer::GetGraphicsDeviceInfo().GPUName);
    }

    DebugOverlay::DebugOverlay(ImGuiLibrary library, Platform::ImGuiPlatformBackend platformBackend,
                               Renderer::ImGuiRendererBackend rendererBackend, std::string GPUName) noexcept
        : m_library(std::move(library))
        , m_platformBackend(std::move(platformBackend))
        , m_rendererBackend(std::move(rendererBackend))
        , m_GPUName(std::move(GPUName))
    {}

    void DebugOverlay::StartFrame(const Platform::Window& window)
    {
        // The scale of the interface: the display scale of Windows (2.0 on a 4K monitor at 200%) times the UI scale chosen
        // in the menu. The style is rebuilt only when the scale changes, and before the frame starts, because ImGui picks
        // the font for the whole frame in NewFrame().
        const float scale = window.GetDisplayScale() * m_userUIScale;
        if (scale != m_appliedScale)
        {
            m_library.SetScale(scale);
            m_appliedScale = scale;
        }

        // The backends pass ImGui the window size, the time and the input of this frame.
        m_rendererBackend.StartFrame();
        m_platformBackend.StartFrame();
        ImGui::NewFrame();
    }

    void DebugOverlay::FinishFrame()
    {
        // ImGui turns the recorded windows into lists of triangles, and the OpenGL backend draws them.
        ImGui::Render();
        m_rendererBackend.DrawFrame();

        // Remember moved or resized windows for the next run.
        m_library.SaveSettingsIfChanged();
    }

    void DebugOverlay::Draw(const DebugOverlayContext& context)
    {
        PROFILE_ZONE();

        // 1. Start the frame.
        StartFrame(context.window);

        // 2. Describe the windows. Nothing is drawn yet: ImGui only records what has to be drawn.
        //    While the overlay is hidden the ImGui frame still runs, just without windows: ImGui keeps receiving the
        //    input and the time, so it is in a consistent state when the overlay is shown again. An empty frame costs
        //    practically nothing.
        entt::registry& registry = context.registry;
        Gameplay::GameplayState& gameplay = context.gameplay;

        if (m_isVisible)
        {
            DrawMainMenuBar(context);

            // Every window is in a file of its own and gets only what it shows from the context.
            if (m_isAudioWindowOpen)
                m_audioWindow.Draw(&m_isAudioWindowOpen, context.audio, context.saveRequests.sounds);

            if (m_isAnimationWindowOpen)
                DrawAnimationWindow(&m_isAnimationWindowOpen, context.registry, context.renderAssets.models);

            if (m_isControlsWindowOpen)
                DrawControlsWindow(&m_isControlsWindowOpen, context.inputBindings);

            DrawGraphicsWindows(m_isGraphicsWindowOpen,
                                {.settings = context.renderSettings,
                                 .statistics = context.renderStatistics,
                                 .eyeAdaptation = context.eyeAdaptation,
                                 .levelStatistics = context.levelStatistics,
                                 .isLevelReloadRequested = context.isLevelReloadRequested,
                                 .lightmap = context.lightmap,
                                 .sun = context.sun,
                                 .saveRequests = context.saveRequests});

            if (m_isPlayerWindowOpen)
                DrawPlayerWindow(&m_isPlayerWindowOpen, gameplay, registry, context.audio, context.saveRequests.player);

            if (m_isEnemiesWindowOpen)
                DrawEnemiesWindow(&m_isEnemiesWindowOpen, gameplay, registry, context.saveRequests.enemies);

            if (m_isWorldWindowOpen)
                DrawWorldWindow(&m_isWorldWindowOpen, gameplay.physicsSettings, context.collisionSettings, gameplay.effects,
                                gameplay.shells, gameplay.fogWisps.settings, gameplay.windLitter.settings, gameplay.crows,
                                registry, context.saveRequests.world);
        }

        // The FPS counter or the performance panel stays while the rest of the overlay is hidden (see Display > Show
        // performance); it is drawn before the console, so the console covers it.
        DrawPerformanceOverlay(m_performanceDisplay, m_isVisible, context.frameStatistics, context.window,
                               context.frameLimiter, m_GPUName);

        // The console is drawn even while the rest of the overlay is hidden: it has its own key.
        m_consoleWindow.Draw(context.logHistory);

        // 3. Draw what was described.
        FinishFrame();
    }

    void DebugOverlay::DrawBakeScreen(const Platform::Window& window, LightmapControls& lightmap)
    {
        PROFILE_ZONE();
        StartFrame(window);

        // One window in the middle of the screen, always there: it cannot be moved, closed or folded.
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(ScaleToUI(440.0f), 0.0f));
        constexpr ImGuiWindowFlags Flags = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                                           ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings;
        if (ImGui::Begin(lightmap.isDraft ? "Baking the lightmap (draft)" : "Baking the lightmap", nullptr, Flags))
        {
            ImGui::TextWrapped("The game is paused, so the baker gets the whole computer. It goes on by itself when the "
                               "bake is done.");
            ImGui::Spacing();

            const std::string percent = std::format("{:.0f}%", lightmap.progress * 100.0f);
            ImGui::ProgressBar(lightmap.progress, ImVec2(-1.0f, 0.0f), percent.c_str());

            // The time left, guessed from the speed so far: the faces take about the same time each, so the part done
            // in the time passed tells the rest. Too early (under 2%) the guess jumps around, so it is not shown.
            const int passed = static_cast<int>(lightmap.elapsedSeconds);
            if (lightmap.progress > 0.02f)
            {
                const int left = static_cast<int>(lightmap.elapsedSeconds * (1.0f - lightmap.progress) / lightmap.progress);
                ImGui::Text("%d:%02d passed, about %d:%02d left", passed / 60, passed % 60, left / 60, left % 60);
            }
            else
                ImGui::Text("%d:%02d passed", passed / 60, passed % 60);

            ImGui::Spacing();
            if (ImGui::Button("Cancel"))
                lightmap.isCancelRequested = true;
        }
        ImGui::End();

        FinishFrame();
    }

    void DebugOverlay::ToggleVisibility() noexcept
    {
        m_isVisible = !m_isVisible;
    }

    bool DebugOverlay::IsVisible() const noexcept
    {
        return m_isVisible;
    }

    void DebugOverlay::ToggleConsole() noexcept
    {
        m_consoleWindow.Toggle();
    }

    bool DebugOverlay::IsConsoleOpen() const noexcept
    {
        return m_consoleWindow.IsOpen();
    }

    void DebugOverlay::DrawMainMenuBar(const DebugOverlayContext& context)
    {
        // BeginMainMenuBar() creates a bar along the top edge of the screen. Most windows have their own item in the bar,
        // so they open with one click; the display settings, the Graphics windows and the tools are menus that drop down.
        if (!ImGui::BeginMainMenuBar())
            return;

        DrawDisplayMenu(context);
        DrawLevelsMenu(context);
        DrawGraphicsMenu();

        // MenuItem(label, shortcut, bool*) directly in the bar is a button that flips the bool when clicked and stays
        // highlighted while it is true, so the bar shows which windows are open.
        ImGui::MenuItem("Player", nullptr, &m_isPlayerWindowOpen);
        ImGui::MenuItem("Enemies", nullptr, &m_isEnemiesWindowOpen);
        ImGui::MenuItem("World", nullptr, &m_isWorldWindowOpen);
        ImGui::MenuItem("Audio", nullptr, &m_isAudioWindowOpen);

        DrawToolsMenu();

        ImGui::EndMainMenuBar();
    }

    void DebugOverlay::DrawLevelsMenu(const DebugOverlayContext& context)
    {
        if (!ImGui::BeginMenu("Levels"))
            return;

        // A submenu per episode, a level per item, the level now checked. A click only asks for the level: it is loaded
        // at the start of the next frame (see Application::ChangeLevel).
        for (const World::Episode& episode : context.episodes)
        {
            if (!ImGui::BeginMenu(episode.name.c_str()))
                continue;

            for (const std::string& levelPath : episode.levelPaths)
            {
                const std::string name = World::GetLevelName(levelPath);
                const bool isCurrentLevel = levelPath == context.levelPath;
                if (ImGui::MenuItem(name.c_str(), nullptr, isCurrentLevel) && !isCurrentLevel)
                    context.requestedLevelPath = levelPath;
                ImGui::SetItemTooltip("%s", levelPath.c_str());
            }

            ImGui::EndMenu();
        }

        ImGui::Separator();
        if (ImGui::MenuItem("Restart level"))
            context.isLevelRestartRequested = true;
        ImGui::SetItemTooltip("The level from the start: the map loaded again, the dogs back, the player at the start\n"
                              "with full health. The settings stay as they are.");

        ImGui::EndMenu();
    }

    void DebugOverlay::DrawGraphicsMenu()
    {
        if (!ImGui::BeginMenu("Graphics"))
            return;

        // One item per window, checked while it is open; clicking it opens or closes the window.
        for (std::size_t index = 0; index < m_isGraphicsWindowOpen.size(); ++index)
            ImGui::MenuItem(GetGraphicsWindowName(static_cast<GraphicsWindow>(index)), nullptr,
                            &m_isGraphicsWindowOpen[index]);

        ImGui::EndMenu();
    }

    void DebugOverlay::DrawDisplayMenu(const DebugOverlayContext& context)
    {
        // BeginMenu() adds a menu that opens on click; it returns true only while it is open, and only then must
        // EndMenu() be called. A BeginMenu() inside an open menu becomes a submenu.
        if (!ImGui::BeginMenu("Display"))
            return;

        // One item per mode, the current one checked, like the FPS limits below. The tooltip is set right after
        // BeginMenu(), so it belongs to the "Screen mode" item whether the submenu is open or not.
        const bool isScreenModeMenuOpen = ImGui::BeginMenu("Screen mode");
        ImGui::SetItemTooltip("Alt+Enter switches between Windowed and Borderless.");
        if (isScreenModeMenuOpen)
        {
            for (std::size_t index = 0; index < Platform::ScreenModeNames.size(); ++index)
            {
                const auto mode = static_cast<Platform::ScreenMode>(index);
                const bool isCurrentMode = context.window.GetScreenMode() == mode;
                // data() is safe here: the names are string literals, which end with a zero like ImGui expects.
                if (ImGui::MenuItem(Platform::ScreenModeNames[index].data(), nullptr, isCurrentMode) && !isCurrentMode)
                    context.window.SetScreenMode(mode);
            }

            ImGui::EndMenu();
        }

        // Here MenuItem(label, shortcut, bool) only shows the check mark and returns true when clicked, because the state
        // belongs to the window, not to the overlay.
        const bool isVSyncMenuOpen = ImGui::BeginMenu("V-Sync");
        ImGui::SetItemTooltip("Waits for the monitor refresh: no tearing, but FPS never exceeds the refresh rate.\n"
                              "Adaptive: a late frame is shown at once (a short tear) instead of halving the FPS.");
        if (isVSyncMenuOpen)
        {
            for (std::size_t index = 0; index < Platform::VSyncModeNames.size(); ++index)
            {
                const auto mode = static_cast<Platform::VSyncMode>(index);
                const bool isCurrentMode = context.window.GetVSyncMode() == mode;
                if (ImGui::MenuItem(Platform::VSyncModeNames[index].data(), nullptr, isCurrentMode) && !isCurrentMode)
                    context.window.SetVSyncMode(mode);
            }

            ImGui::EndMenu();
        }

        // One item per limit, the current one checked (like radio buttons).
        if (ImGui::BeginMenu("FPS limit"))
        {
            for (const int limit : FPSLimits)
            {
                const bool isCurrentLimit = context.frameLimiter.GetMaxFPS() == limit;
                if (ImGui::MenuItem(FormatFPSLimit(limit).c_str(), nullptr, isCurrentLimit))
                    context.frameLimiter.SetMaxFPS(limit);
            }

            ImGui::EndMenu();
        }

        // The tooltip belongs to the "UI scale" item itself, so it is set right after BeginMenu(), whether the submenu is
        // open or not.
        const bool isUIScaleMenuOpen = ImGui::BeginMenu("UI scale");
        ImGui::SetItemTooltip("Multiplies the display scale of Windows (now %.0f%%).",
                              context.window.GetDisplayScale() * 100.0f);
        if (isUIScaleMenuOpen)
        {
            for (const float userScale : UserUIScales)
            {
                const std::string label = std::format("{:.0f}%", userScale * 100.0f);
                if (ImGui::MenuItem(label.c_str(), nullptr, m_userUIScale == userScale))
                    m_userUIScale = userScale;
            }

            ImGui::EndMenu();
        }

        // The numbers of the frame in the top-left corner, one item per choice, the current one checked.
        ImGui::Separator();
        const bool isPerformanceMenuOpen = ImGui::BeginMenu("Show performance");
        ImGui::SetItemTooltip("Stays on the screen after the overlay is hidden (F1); the mouse goes through it.");
        if (isPerformanceMenuOpen)
        {
            for (std::size_t index = 0; index < PerformanceDisplayNames.size(); ++index)
            {
                const auto display = static_cast<PerformanceDisplay>(index);
                if (ImGui::MenuItem(PerformanceDisplayNames[index].data(), nullptr, m_performanceDisplay == display))
                    m_performanceDisplay = display;
            }

            ImGui::EndMenu();
        }

        ImGui::EndMenu();
    }

    void DebugOverlay::DrawToolsMenu()
    {
        if (!ImGui::BeginMenu("Tools"))
            return;

        // Inside a menu MenuItem(label, shortcut, bool*) flips the bool and shows a check mark while it is true.
        ImGui::MenuItem("Console", "`", m_consoleWindow.GetOpenFlag());
        ImGui::SetItemTooltip("Also the ` key (left of 1), even while the overlay is hidden.");
        ImGui::MenuItem("Animation", nullptr, &m_isAnimationWindowOpen);
        ImGui::SetItemTooltip("The animated models of the level: their clips, played, scrubbed and cut into segments.");
        ImGui::MenuItem("Controls", nullptr, &m_isControlsWindowOpen);
        ImGui::SetItemTooltip("Every key and mouse button of the game and of the developer tools.");

        ImGui::EndMenu();
    }
}
