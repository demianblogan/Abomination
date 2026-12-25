#pragma once

#include "UI/DeathScreen.h"
#include "UI/LoadingScreen.h"
#include "UI/MainMenu.h"
#include "UI/OptionsMenu.h"
#include "UI/LettersMenu.h"
#include "UI/PauseMenu.h"

#include <entt/entt.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <expected>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Rml
{
    class Context;
    class ElementDocument;
}

namespace Abomination::Gameplay
{
    struct GameplayState;
}

namespace Abomination::Platform
{
    class RmlUiFileInterface;
    class RmlUiPlatformBackend;
    class Window;
}

namespace Abomination::Renderer
{
    class GLShaderProgram;
    class RmlUiRendererBackend;
}

namespace Abomination::UI
{
    class HUD;
    struct ButtonPrompt;

    // The game interface (the HUD, the death screen, later the menus), built with RmlUi: documents written like web pages
    // (.rml, like HTML) with style sheets (.rcss, like CSS) in Assets/UI. RmlUi lays them out, handles the mouse and the
    // keyboard, and draws them through the two backends (Platform for SDL, Renderer for OpenGL), the way the debug overlay
    // uses Dear ImGui.
    //
    // Sizes in the documents are given in dp ("density-independent pixels") for a window 1080 pixels high; the interface
    // scales with the height of the window, so it fills the same share of the screen at any resolution.
    //
    // RmlUi has one global state, so only one GameUI may exist. Move-only.
    class GameUI
    {
    public:
        // Starts RmlUi, loads the fonts of the game and the documents. assetsDirectory holds Fonts/ and UI/. The window
        // (and its OpenGL context) must live longer than the GameUI: RmlUi gives its textures back when it shuts down.
        [[nodiscard]] static std::expected<GameUI, std::string> Create(const Platform::Window& window,
                                                                       const std::filesystem::path& assetsDirectory);

        GameUI(const GameUI&) = delete;
        GameUI& operator=(const GameUI&) = delete;

        GameUI(GameUI&& other) noexcept;
        GameUI& operator=(GameUI&& other) noexcept;

        ~GameUI();

        // Once per frame: the size of the window in pixels (the layout follows it), and whether the interface gets the
        // mouse and the keyboard (only while the cursor is free). Lets RmlUi update its animations and layout.
        void Update(glm::vec2 viewportSize, bool isInputEnabled);

        // Once per frame, before Update: the HUD shows the state of the player (see HUD), the death screen their death
        // (see DeathScreen). Both only in the level (isInLevel); in the menu they are hidden.
        void UpdateHUD(const Gameplay::GameplayState& gameplay, const entt::registry& registry, glm::vec2 viewportSize,
                       float deltaTime, bool isInLevel);

        // The main menu (see MainMenu): shown on its screen; moved on by the real time of the frame.
        void ShowMainMenu(bool isShown);
        void UpdateMainMenu(float deltaTime);

        // The pause menu (see PauseMenu): shown while the game is paused; moved on by the real time of the frame; how far
        // the dark behind it has come (0..1); the item chosen since the last call, once.
        void ShowPauseMenu(bool isShown);
        void UpdatePauseMenu(float deltaTime);
        [[nodiscard]] float GetPauseDarkening() const;
        [[nodiscard]] PauseMenuChoice TakePauseMenuChoice();

        // The letters of the story (see LettersMenu), shown over the stopped game as the pause menu is (GetPauseDarkening is
        // theirs then): the letter just found opens out of the picture of its hint; the journal of all of them; whether they
        // are shown, whether it is the journal; taken off the screen at once; moved on by the real time
        // of the frame; whether the player closed them since the last call, once.
        void ShowFoundLetter(std::string_view text);
        void ShowLettersJournal(Journal journal);
        [[nodiscard]] bool AreLettersShown() const;
        [[nodiscard]] bool IsLettersJournalShown() const;
        void CloseLetters();
        void UpdateLetters(float deltaTime);
        [[nodiscard]] bool TakeLettersClosing();

        // The sounds of the main menu, the pause menu, the letters and the options since the last call, once (see MenuSound).
        [[nodiscard]] std::vector<MenuSound> TakeMenuSounds();

        // The keys of the menu shown in front (the options over the main menu or the pause menu, else that menu): its
        // selection (an arrow: step -1 up, 1 down; Enter; Esc; left and right change a value).
        void MoveInMenu(int step);
        void PressInMenu();
        void GoBackInMenu();
        void ChangeInMenu(int step);

        // Once per frame while the player uses a gamepad in a menu: the hidden cursor no longer lies on any item, and
        // something is always selected (see MenuScreen::KeepSelection). The Menu button in the pause menu: see
        // PauseMenu::Resume; over the letters it closes them.
        void UseGamepadInMenu();
        void ResumeFromPauseMenu();

        // KEY BINDINGS of the options (see OptionsMenu::BindInput): whether a key waits; the key or button pressed for it;
        // Esc for it; Delete; the wheel of the mouse (notches); whether a button of the mouse is held.
        [[nodiscard]] bool IsMenuWaitingForInput() const;
        void BindInMenu(const BoundInput& input);
        void CancelBindingInMenu();
        void ClearBindingInMenu();
        void ScrollMenu(float notches);
        void SetMenuMouseHeld(bool isHeld);
        // The gamepad as it is now, for its picture in the options (see GamepadLetter).
        void SetMenuGamepad(const Input::Gamepad& gamepad);

        // What the Gameplay options let the HUD show (see HUD::SetGameplayOptions).
        void SetGameplayOptions(const GameplayOptions& options);

        // The buttons the hints of a letter and of the flashlight found name (see HUD::SetLetterPrompt).
        void SetLetterPrompt(const ButtonPrompt& prompt);
        void SetFlashlightPrompt(const ButtonPrompt& prompt);

        // The options (see OptionsMenu): the options now and the resolutions of the monitor; the options
        // after each change, once; whether to save them, once; how much of the title of the menu is seen.
        void SetMenuOptions(const GameOptions& options);
        void SetMenuDefaultGraphics(const GraphicsOptions& options);
        void SetDisplayResolutions(const Platform::DisplayResolutions& resolutions);
        [[nodiscard]] std::optional<GameOptions> TakeChangedOptions();
        [[nodiscard]] bool TakeOptionsToSave();
        [[nodiscard]] float GetMainMenuTitleOpacity() const;

        // The frames a second in the corner of the screen (Assets/UI/FPSCounter.rml); empty hides them.
        void SetFPSCounter(std::optional<int> framesPerSecond);

        // The item of the main menu chosen since the last call, once; the fogs behind the selected items of the menus.
        [[nodiscard]] MainMenuChoice TakeMainMenuChoice();
        [[nodiscard]] std::vector<MenuFog> GetMenuFogs();

        // The loading screen (see LoadingScreen): shown on its screen; the level that loads; the level ready; moved on by
        // the real time of the frame; the slot its fill is drawn into, empty when there is none.
        void ShowLoadingScreen(bool isShown);
        void SetLoadingLevel(const LoadingLevel& level);
        void SetLevelLoaded();
        void UpdateLoadingScreen(float deltaTime);
        [[nodiscard]] std::optional<glm::vec4> GetLoadingFillRect() const;

        // The splash screen, the picture of the studio (Assets/UI/Splash.rml).
        void ShowSplash(bool isShown);

        // The black between two screens of the game, over everything: 0 (none) .. 1 (all black). See ScreenFlow.
        void SetFade(float darkness);

        // Draws the visible documents over the game with the program (Shaders/GameUI). Returns the number of draw calls.
        int Render(glm::vec2 viewportSize, const Renderer::GLShaderProgram& program);

        // For Window::SetRmlUiBackend: the window passes its keyboard and mouse events to it.
        [[nodiscard]] Platform::RmlUiPlatformBackend* GetPlatformBackend() const noexcept;

    private:
        // The menu that takes the keys: the options while they are open, else the pause menu while it is shown, else the
        // main menu.
        [[nodiscard]] MenuScreen& GetFrontMenu();

        GameUI();

        void Destroy() noexcept;

        // RmlUi keeps pointers to the backends and the file interface, so they live on the heap and keep their address
        // when GameUI moves.
        std::unique_ptr<Platform::RmlUiPlatformBackend> m_platformBackend;
        std::unique_ptr<Renderer::RmlUiRendererBackend> m_rendererBackend;
        std::unique_ptr<Platform::RmlUiFileInterface> m_fileInterface;

        // Owned by RmlUi; destroyed with it in Rml::Shutdown().
        Rml::Context* m_context = nullptr;

        // On the heap: its data model keeps the addresses of its values (see HUD::Load).
        std::unique_ptr<HUD> m_hud;

        // Owned by the context (its document), like the HUD.
        DeathScreen m_deathScreen;

        // Owned by the context (its document), like the death screen.
        LoadingScreen m_loadingScreen;

        // On the heap: RmlUi keeps their addresses as the listeners of the clicks (see MenuScreen). The options before the
        // main menu and the pause menu, which open them: they are destroyed first.
        std::unique_ptr<OptionsMenu> m_optionsMenu;
        std::unique_ptr<MainMenu> m_mainMenu;
        std::unique_ptr<PauseMenu> m_pauseMenu;
        std::unique_ptr<LettersMenu> m_lettersMenu;

        // Owned by the context: the splash screen.
        Rml::ElementDocument* m_splashDocument = nullptr;

        // Owned by the context: the black of the fades (Assets/UI/Fade.rml).
        Rml::ElementDocument* m_fadeDocument = nullptr;

        // Owned by the context: the frames a second, and the number it shows now (so it is set only when it changes).
        Rml::ElementDocument* m_fpsDocument = nullptr;
        Rml::Element* m_fpsText = nullptr;
        std::optional<int> m_shownFPS;
    };
}
