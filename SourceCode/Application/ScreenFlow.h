#pragma once

#include <optional>

namespace Abomination
{
    // The screens of the game, one at a time.
    enum class GameScreen
    {
        Splash,   // The picture of the studio, first of all.
        MainMenu, // The menu over a still scene; nothing of the game runs.
        Loading,  // The level loads, then waits for a key (see UI::LoadingScreen).
        Level,    // The game itself.
    };

    // How long the screen goes black before another screen, and how long it takes to come back (seconds of real time).
    constexpr float ScreenFadeOutDuration = 0.5f;
    constexpr float ScreenFadeInDuration = 0.5f;

    // How long the splash screen is seen between its fades (seconds), unless a key or a button skips it.
    constexpr float SplashDuration = 2.0f;

    // How long the screen goes black when the player quits from the menu, before the game closes (seconds).
    constexpr float QuitFadeDuration = 1.0f;

    // The way from one screen of the game to another, through black: the screen fades out, the next one is made while it
    // is black, and it fades in. Only the timing lives here; the application does what a screen
    // needs and the game interface draws the black (see UI::GameUI::SetFade).
    //
    //   darkness  1 |‾‾\               /‾‾‾‾‾\
    //               |   \             /       \
    //             0 |    \___________/         \_________
    //               +-- fade in --+-- shown --+ fade out + fade in --> time
    //                   (first)     GoTo(next)    ^ the screen changes here, at full black
    class ScreenFlow
    {
    public:
        // The game starts on this screen, from black (isFadingIn) or at once: a run that measures the frames must see the
        // level from its first frame, as before there were screens.
        explicit ScreenFlow(GameScreen firstScreen, bool isFadingIn = true);

        // Once per frame, with the real length of the frame (seconds): the game may be slowed down, the fade is not.
        void Update(float deltaTime);

        // Starts the way to another screen. Ignored while the screen is already changing (a second click on Start, say);
        // returns whether it started.
        bool GoTo(GameScreen nextScreen);

        // The screen that has just begun, once: the frame it begins (at full black) the application prepares it, before
        // it fades in. Empty in every other frame. The first screen begins too, in the first frame.
        [[nodiscard]] std::optional<GameScreen> TakeBegunScreen();

        // The screen shown now (during a fade out, still the old one).
        [[nodiscard]] GameScreen GetScreen() const noexcept;

        // How black the picture is: 0 (all seen) .. 1 (black), smooth at both ends.
        [[nodiscard]] float GetDarkness() const noexcept;

        // How long the screen has been fully seen, since its fade in ended (seconds); 0 while it fades.
        [[nodiscard]] float GetTimeShown() const noexcept;

        // Whether the screen is fading out towards another one: then the old screen takes no more choices.
        [[nodiscard]] bool IsLeaving() const noexcept;

    private:
        enum class Phase
        {
            FadingIn,
            Shown,
            FadingOut,
        };

        GameScreen m_screen;
        std::optional<GameScreen> m_nextScreen;
        std::optional<GameScreen> m_begunScreen;
        Phase m_phase = Phase::FadingIn;

        // How far the present fade is: 0 at its start, 1 at its end.
        float m_progress = 0.0f;

        float m_timeShown = 0.0f;
    };
}
