#pragma once

#include "Input/Gamepad.h"
#include "UI/GameOptions.h"

#include <array>
#include <string>
#include <string_view>

namespace Rml
{
    class Element;
    class ElementDocument;
}

namespace Abomination::UI
{
    // Whether a row of the GAMEPAD tab (see GamepadRow; -1 for none) is about this button of the gamepad: SENSITIVITY and
    // INVERT Y are about the stick that looks (the left one with the sticks swapped), AIM ASSIST about it and the trigger
    // that fires, DEAD ZONE and SWAP STICKS about both sticks.
    [[nodiscard]] bool IsGamepadPartOfRow(Input::GamepadButton button, int row, const GamepadOptions& options);

    // The large letter of the GAMEPAD tab: the gamepad in the hands drawn in ink, with lines from its buttons to the words
    // telling what they do. The parts the selected row is about are red; DEAD ZONE shows a ring around each stick as large
    // as the zone, VIBRATION waves that shake at the grips as strongly as the gamepad would. A button held on the gamepad is
    // lit in the picture, so the player finds it without looking down.
    //
    // Both gamepads, Xbox and PlayStation, are in the document with their places (Assets/UI/Options.rml, made by
    // Tools/GamepadPictures); this only shows one of them and gives its parts their classes.
    class GamepadLetter
    {
    public:
        // Finds the elements of the letter in the document of the options.
        void Find(Rml::ElementDocument& document);

        // Once per frame: isShown while the tab is on the screen (the letter fades in and out), row is the row selected (-1
        // for none: the tabs, SAVE).
        void Update(bool isShown, int row, const GamepadOptions& options, const Input::Gamepad& gamepad, float deltaTime);

    private:
        static constexpr std::size_t PartCount = 16;

        // One gamepad: its whole picture, its buttons, the lines with their words, the words of the two sticks, the rings.
        struct Picture
        {
            Rml::Element* whole = nullptr;
            std::array<Rml::Element*, PartCount> parts{};
            std::array<Rml::Element*, PartCount> callouts{};
            std::array<Rml::Element*, 2> stickCaptions{};
            std::array<Rml::Element*, 2> deadZones{};
        };

        void UpdatePicture(Picture& picture, int row, const GamepadOptions& options, const Input::Gamepad& gamepad);
        void UpdateWaves(int row, const GamepadOptions& options, float deltaTime);
        void UpdateWords(int row);

        Rml::Element* m_letter = nullptr;
        Rml::Element* m_title = nullptr;
        Rml::Element* m_text = nullptr;
        // Of the left and of the right grip.
        std::array<Rml::Element*, 2> m_waves{};
        // By the number of their kind (Input::GamepadKind).
        std::array<Picture, 2> m_pictures{};

        float m_opacity = 0.0f;
        // Where the shaking of the waves is, in turns (0..1).
        float m_wavePhase = 0.0f;
        // What the letter says now: its words and the captions of the sticks are set only when they change.
        std::string_view m_shownTitle;
        bool m_areCaptionsSwapped = false;
    };
}
