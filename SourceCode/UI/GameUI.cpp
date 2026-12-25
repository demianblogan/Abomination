#include "UI/GameUI.h"

#include "Core/Files/FileSystem.h"
#include "Core/Logging/Log.h"
#include "Core/Profiling/ProfileZone.h"
#include "Platform/RmlUiFileInterface.h"
#include "Platform/RmlUiPlatformBackend.h"
#include "Platform/Window.h"
#include "Renderer/RmlUiRendererBackend.h"
#include "UI/HUD.h"
#include "UI/StyleValues.h"

#include <RmlUi/Core.h>

#include <algorithm>
#include <array>
#include <format>
#include <iterator>
#include <string_view>
#include <utility>

namespace Abomination::UI
{
    using Core::LogCategory;
    using Core::LogLevel;

    namespace
    {
        // The fonts of the game (relative to the assets folder): Oswald for the HUD and every ordinary text, Cormorant SC
        // for titles, Alegreya SC Lining for the items of the menus (Alegreya SC with digits as tall as its capitals, see
        // Documentation/ASSETS.md), Alegreya for paragraphs (a variable font: RmlUi loads all its weights, regular
        // to black). Documents choose them by their family names, "Oswald", "Cormorant SC", "Alegreya SC Lining",
        // "Alegreya" and "Caveat" (the handwriting of the letters, variable too).
        // All have every letter of the five languages of the game (a test checks it). IM Fell English SC, for the names of the
        // episodes in the journal of the letters ("IM FELL English SC"), has the Latin ones only.
        constexpr std::array<std::string_view, 6> FontPaths = {"Fonts/OswaldBold.ttf", "Fonts/CormorantSCBold.ttf",
                                                               "Fonts/AlegreyaSCLiningBold.ttf", "Fonts/Alegreya.ttf",
                                                               "Fonts/Caveat.ttf", "Fonts/IMFellEnglishSC.ttf"};

        // The documents, relative to the assets folder.
        constexpr std::string_view HUDDocumentPath = "UI/HUD.rml";
        constexpr std::string_view DeathScreenDocumentPath = "UI/DeathScreen.rml";
        constexpr std::string_view MainMenuDocumentPath = "UI/MainMenu.rml";
        constexpr std::string_view OptionsDocumentPath = "UI/Options.rml";
        constexpr std::string_view PauseMenuDocumentPath = "UI/PauseMenu.rml";
        constexpr std::string_view LettersDocumentPath = "UI/Letters.rml";
        constexpr std::string_view FadeDocumentPath = "UI/Fade.rml";
        constexpr std::string_view LoadingScreenDocumentPath = "UI/LoadingScreen.rml";
        constexpr std::string_view FPSCounterDocumentPath = "UI/FPSCounter.rml";
        constexpr std::string_view SplashDocumentPath = "UI/Splash.rml";

        // The window height the sizes in the documents are written for: 1 dp is 1 pixel in a window 1080 pixels high.
        constexpr float ReferenceHeight = 1080.0f;
    }

    std::expected<GameUI, std::string> GameUI::Create(const Platform::Window& window,
                                                  const std::filesystem::path& assetsDirectory)
    {
        GameUI gameUI;
        gameUI.m_platformBackend = std::make_unique<Platform::RmlUiPlatformBackend>(window.GetSDLWindow());
        gameUI.m_rendererBackend = std::make_unique<Renderer::RmlUiRendererBackend>();
        gameUI.m_fileInterface = std::make_unique<Platform::RmlUiFileInterface>();

        // The backends are given before RmlUi starts, as it asks. The files are opened by their wide names (see
        // RmlUiFileInterface): the game may stand in any folder.
        Rml::SetFileInterface(gameUI.m_fileInterface.get());
        Rml::SetSystemInterface(gameUI.m_platformBackend.get());
        Rml::SetRenderInterface(gameUI.m_rendererBackend.get());
        if (!Rml::Initialise())
            return std::unexpected("Failed to start RmlUi");

        for (const std::string_view fontPath : FontPaths)
        {
            if (!Rml::LoadFontFace(Core::ToUTF8String(assetsDirectory / fontPath)))
            {
                Rml::Shutdown();
                return std::unexpected(std::format("Failed to load the font {}", fontPath));
            }
        }

        // A context is one screen of documents; the game has one, as big as the window.
        const Rml::Vector2i size(window.GetWidthInPixels(), window.GetHeightInPixels());
        gameUI.m_context = Rml::CreateContext("game", size);
        if (gameUI.m_context == nullptr)
        {
            Rml::Shutdown();
            return std::unexpected("Failed to create the RmlUi context");
        }

        gameUI.m_hud = HUD::Load(*gameUI.m_context, Core::ToUTF8String(assetsDirectory / HUDDocumentPath));
        gameUI.m_deathScreen =
            DeathScreen::Load(*gameUI.m_context, Core::ToUTF8String(assetsDirectory / DeathScreenDocumentPath));
        // The options are opened by the main menu and the pause menu, over them: loaded first, then put over them.
        gameUI.m_optionsMenu =
            OptionsMenu::Load(*gameUI.m_context, Core::ToUTF8String(assetsDirectory / OptionsDocumentPath));
        gameUI.m_mainMenu = MainMenu::Load(*gameUI.m_context, Core::ToUTF8String(assetsDirectory / MainMenuDocumentPath),
                                           *gameUI.m_optionsMenu);
        gameUI.m_pauseMenu = PauseMenu::Load(*gameUI.m_context, Core::ToUTF8String(assetsDirectory / PauseMenuDocumentPath),
                                             *gameUI.m_optionsMenu);
        gameUI.m_optionsMenu->PullToFront();
        gameUI.m_lettersMenu =
            LettersMenu::Load(*gameUI.m_context, Core::ToUTF8String(assetsDirectory / LettersDocumentPath));
        gameUI.m_loadingScreen =
            LoadingScreen::Load(*gameUI.m_context, Core::ToUTF8String(assetsDirectory / LoadingScreenDocumentPath));
        gameUI.m_splashDocument = gameUI.m_context->LoadDocument(Core::ToUTF8String(assetsDirectory / SplashDocumentPath));
        if (gameUI.m_splashDocument == nullptr)
            Core::Log::Write(LogCategory::UI, LogLevel::Warning, "Splash screen not loaded: {}", SplashDocumentPath);
        gameUI.m_fadeDocument = gameUI.m_context->LoadDocument(Core::ToUTF8String(assetsDirectory / FadeDocumentPath));
        if (gameUI.m_fadeDocument == nullptr)
            Core::Log::Write(LogCategory::UI, LogLevel::Warning, "Fade not loaded: {}", FadeDocumentPath);
        gameUI.m_fpsDocument = gameUI.m_context->LoadDocument(Core::ToUTF8String(assetsDirectory / FPSCounterDocumentPath));
        if (gameUI.m_fpsDocument == nullptr)
            Core::Log::Write(LogCategory::UI, LogLevel::Warning, "FPS counter not loaded: {}", FPSCounterDocumentPath);
        else
            gameUI.m_fpsText = gameUI.m_fpsDocument->GetElementById("fps");
        gameUI.m_platformBackend->SetContext(gameUI.m_context);

        Core::Log::Write(LogCategory::UI, LogLevel::Info, "Game interface started (RmlUi {})", Rml::GetVersion());
        return gameUI;
    }

    GameUI::GameUI() = default;

    GameUI::GameUI(GameUI&& other) noexcept
        : m_platformBackend(std::move(other.m_platformBackend))
        , m_rendererBackend(std::move(other.m_rendererBackend))
        , m_fileInterface(std::move(other.m_fileInterface))
        , m_context(std::exchange(other.m_context, nullptr))
        , m_hud(std::move(other.m_hud))
        , m_deathScreen(std::exchange(other.m_deathScreen, DeathScreen{}))
        , m_loadingScreen(std::exchange(other.m_loadingScreen, LoadingScreen{}))
        , m_optionsMenu(std::move(other.m_optionsMenu))
        , m_mainMenu(std::move(other.m_mainMenu))
        , m_pauseMenu(std::move(other.m_pauseMenu))
        , m_lettersMenu(std::move(other.m_lettersMenu))
        , m_splashDocument(std::exchange(other.m_splashDocument, nullptr))
        , m_fadeDocument(std::exchange(other.m_fadeDocument, nullptr))
        , m_fpsDocument(std::exchange(other.m_fpsDocument, nullptr))
        , m_fpsText(std::exchange(other.m_fpsText, nullptr))
        , m_shownFPS(std::exchange(other.m_shownFPS, std::nullopt))
    {}

    GameUI& GameUI::operator=(GameUI&& other) noexcept
    {
        if (this != &other)
        {
            Destroy();
            m_platformBackend = std::move(other.m_platformBackend);
            m_rendererBackend = std::move(other.m_rendererBackend);
            m_fileInterface = std::move(other.m_fileInterface);
            m_context = std::exchange(other.m_context, nullptr);
            m_hud = std::move(other.m_hud);
            m_deathScreen = std::exchange(other.m_deathScreen, DeathScreen{});
            m_loadingScreen = std::exchange(other.m_loadingScreen, LoadingScreen{});
            m_pauseMenu = std::move(other.m_pauseMenu);
            m_mainMenu = std::move(other.m_mainMenu);
            m_optionsMenu = std::move(other.m_optionsMenu);
            m_splashDocument = std::exchange(other.m_splashDocument, nullptr);
            m_fadeDocument = std::exchange(other.m_fadeDocument, nullptr);
            m_fpsDocument = std::exchange(other.m_fpsDocument, nullptr);
            m_fpsText = std::exchange(other.m_fpsText, nullptr);
            m_shownFPS = std::exchange(other.m_shownFPS, std::nullopt);
        }

        return *this;
    }

    GameUI::~GameUI()
    {
        Destroy();
    }

    void GameUI::Destroy() noexcept
    {
        // A moved-from object has no context and must not shut RmlUi down.
        if (m_context == nullptr)
            return;

        // RmlUi destroys its documents and gives back every texture and piece of geometry to the renderer backend, which
        // is destroyed only after that.
        Rml::Shutdown();
        m_context = nullptr;
        m_hud.reset();
        m_deathScreen = DeathScreen{};
        m_loadingScreen = LoadingScreen{};
        m_pauseMenu.reset();
        m_mainMenu.reset();
        m_optionsMenu.reset();
        m_splashDocument = nullptr;
        m_fadeDocument = nullptr;
        m_fpsDocument = nullptr;
        m_fpsText = nullptr;
    }

    void GameUI::Update(glm::vec2 viewportSize, bool isInputEnabled)
    {
        PROFILE_ZONE();

        const Rml::Vector2i size(static_cast<int>(viewportSize.x), static_cast<int>(viewportSize.y));
        if (m_context->GetDimensions() != size)
            m_context->SetDimensions(size);

        // 1 dp = 1 pixel at 1080 pixels of height: 2 pixels on a 4K screen, 0.67 at 720.
        m_context->SetDensityIndependentPixelRatio(viewportSize.y / ReferenceHeight);

        m_platformBackend->SetInputEnabled(isInputEnabled);
        m_context->Update();
    }

    void GameUI::UpdateHUD(const Gameplay::GameplayState& gameplay, const entt::registry& registry, glm::vec2 viewportSize,
                           float deltaTime, bool isInLevel)
    {
        PROFILE_ZONE();

        if (!isInLevel)
        {
            m_hud->Hide();
            m_deathScreen.Hide();
            return;
        }

        m_hud->Update(gameplay, registry, viewportSize, deltaTime);
        m_deathScreen.Update(gameplay);
    }

    MenuScreen& GameUI::GetFrontMenu()
    {
        if (m_optionsMenu->IsShown())
            return *m_optionsMenu;
        if (m_pauseMenu->IsShown())
            return *m_pauseMenu;
        if (m_lettersMenu->IsShown())
            return *m_lettersMenu;
        return *m_mainMenu;
    }

    void GameUI::ShowMainMenu(bool isShown)
    {
        m_mainMenu->SetShown(isShown);
    }

    void GameUI::UpdateMainMenu(float deltaTime)
    {
        m_mainMenu->Update(deltaTime);
    }

    void GameUI::ShowPauseMenu(bool isShown)
    {
        m_pauseMenu->SetShown(isShown);
    }

    void GameUI::UpdatePauseMenu(float deltaTime)
    {
        m_pauseMenu->Update(deltaTime);
    }

    float GameUI::GetPauseDarkening() const
    {
        return m_lettersMenu->IsShown() ? m_lettersMenu->GetDarkening() : m_pauseMenu->GetDarkening();
    }

    void GameUI::ShowFoundLetter(std::string_view text)
    {
        m_lettersMenu->ShowLetter(text, m_hud->GetLetterHintPlace());
    }

    void GameUI::ShowLettersJournal(Journal journal)
    {
        m_lettersMenu->ShowJournal(std::move(journal));
    }

    bool GameUI::IsLettersJournalShown() const
    {
        return m_lettersMenu->IsJournalShown();
    }

    bool GameUI::AreLettersShown() const
    {
        return m_lettersMenu->IsShown();
    }

    void GameUI::CloseLetters()
    {
        m_lettersMenu->Close();
    }

    void GameUI::UpdateLetters(float deltaTime)
    {
        m_lettersMenu->Update(deltaTime);
    }

    bool GameUI::TakeLettersClosing()
    {
        return m_lettersMenu->TakeClosing();
    }

    PauseMenuChoice GameUI::TakePauseMenuChoice()
    {
        return m_pauseMenu->TakeChoice();
    }

    std::vector<MenuSound> GameUI::TakeMenuSounds()
    {
        std::vector<MenuSound> sounds = m_mainMenu->TakeSounds();
        std::ranges::copy(m_pauseMenu->TakeSounds(), std::back_inserter(sounds));
        std::ranges::copy(m_optionsMenu->TakeSounds(), std::back_inserter(sounds));
        std::ranges::copy(m_lettersMenu->TakeSounds(), std::back_inserter(sounds));
        return sounds;
    }

    void GameUI::MoveInMenu(int step)
    {
        GetFrontMenu().MoveSelection(step);
    }

    void GameUI::PressInMenu()
    {
        GetFrontMenu().PressSelected();
    }

    void GameUI::GoBackInMenu()
    {
        GetFrontMenu().GoBack();
    }

    void GameUI::ChangeInMenu(int step)
    {
        GetFrontMenu().ChangeSelected(step);
    }

    void GameUI::UseGamepadInMenu()
    {
        // Until the mouse moves again, RmlUi then has nothing under the cursor.
        m_context->ProcessMouseLeave();
        GetFrontMenu().KeepSelection();
    }

    void GameUI::ResumeFromPauseMenu()
    {
        if (m_lettersMenu->IsShown())
            m_lettersMenu->Resume();
        else
            m_pauseMenu->Resume();
    }

    bool GameUI::IsMenuWaitingForInput() const
    {
        return m_optionsMenu->IsWaitingForInput();
    }

    void GameUI::BindInMenu(const BoundInput& input)
    {
        m_optionsMenu->BindInput(input);
    }

    void GameUI::CancelBindingInMenu()
    {
        m_optionsMenu->CancelBinding();
    }

    void GameUI::ClearBindingInMenu()
    {
        m_optionsMenu->ClearSelectedBinding();
    }

    void GameUI::ScrollMenu(float notches)
    {
        m_optionsMenu->Scroll(notches);
    }

    void GameUI::SetMenuMouseHeld(bool isHeld)
    {
        m_optionsMenu->SetMouseHeld(isHeld);
    }

    void GameUI::SetMenuGamepad(const Input::Gamepad& gamepad)
    {
        m_optionsMenu->SetGamepad(gamepad);
    }

    void GameUI::SetGameplayOptions(const GameplayOptions& options)
    {
        if (m_hud != nullptr)
            m_hud->SetGameplayOptions(options);
    }

    void GameUI::SetLetterPrompt(const ButtonPrompt& prompt)
    {
        if (m_hud != nullptr)
            m_hud->SetLetterPrompt(prompt);
    }

    void GameUI::SetFlashlightPrompt(const ButtonPrompt& prompt)
    {
        if (m_hud != nullptr)
            m_hud->SetFlashlightPrompt(prompt);
    }

    void GameUI::SetMenuOptions(const GameOptions& options)
    {
        m_optionsMenu->SetOptions(options);
    }

    void GameUI::SetMenuDefaultGraphics(const GraphicsOptions& options)
    {
        m_optionsMenu->SetDefaultGraphicsOptions(options);
    }

    void GameUI::SetDisplayResolutions(const Platform::DisplayResolutions& resolutions)
    {
        m_optionsMenu->SetDisplayResolutions(resolutions);
    }

    std::optional<GameOptions> GameUI::TakeChangedOptions()
    {
        return m_optionsMenu->TakeChangedOptions();
    }

    bool GameUI::TakeOptionsToSave()
    {
        return m_optionsMenu->TakeOptionsToSave();
    }

    float GameUI::GetMainMenuTitleOpacity() const
    {
        return m_mainMenu->GetTitleOpacity();
    }

    void GameUI::SetFPSCounter(std::optional<int> framesPerSecond)
    {
        if (m_fpsDocument == nullptr || framesPerSecond == m_shownFPS)
            return;
        m_shownFPS = framesPerSecond;
        UI::SetShown(*m_fpsDocument, framesPerSecond.has_value());
        if (framesPerSecond.has_value() && m_fpsText != nullptr)
            m_fpsText->SetInnerRML(std::format("{} FPS", *framesPerSecond));
    }


    MainMenuChoice GameUI::TakeMainMenuChoice()
    {
        return m_mainMenu->TakeChoice();
    }

    std::vector<MenuFog> GameUI::GetMenuFogs()
    {
        std::vector<MenuFog> fogs = m_mainMenu->GetFogs();
        std::ranges::copy(m_pauseMenu->GetFogs(), std::back_inserter(fogs));
        std::ranges::copy(m_optionsMenu->GetFogs(), std::back_inserter(fogs));
        std::ranges::copy(m_lettersMenu->GetFogs(), std::back_inserter(fogs));
        return fogs;
    }

    void GameUI::ShowLoadingScreen(bool isShown)
    {
        m_loadingScreen.SetShown(isShown);
    }

    void GameUI::SetLoadingLevel(const LoadingLevel& level)
    {
        m_loadingScreen.SetLevel(level);
    }

    void GameUI::SetLevelLoaded()
    {
        m_loadingScreen.SetLoaded();
    }

    void GameUI::UpdateLoadingScreen(float deltaTime)
    {
        m_loadingScreen.Update(deltaTime);
    }

    std::optional<glm::vec4> GameUI::GetLoadingFillRect() const
    {
        return m_loadingScreen.GetFillRect();
    }

    void GameUI::ShowSplash(bool isShown)
    {
        if (m_splashDocument != nullptr)
            UI::SetShown(*m_splashDocument, isShown);
    }

    void GameUI::SetFade(float darkness)
    {
        if (m_fadeDocument == nullptr)
            return;

        // Fully clear, the black is hidden: a document that is not drawn costs nothing.
        UI::SetShown(*m_fadeDocument, darkness > 0.0f);
        SetOpacity(m_fadeDocument, darkness);
    }

    int GameUI::Render(glm::vec2 viewportSize, const Renderer::GLShaderProgram& program)
    {
        PROFILE_ZONE();

        m_rendererBackend->BeginFrame(viewportSize, program);
        m_context->Render();
        m_rendererBackend->EndFrame();
        return m_rendererBackend->GetDrawCallCount();
    }

    Platform::RmlUiPlatformBackend* GameUI::GetPlatformBackend() const noexcept
    {
        return m_platformBackend.get();
    }
}
