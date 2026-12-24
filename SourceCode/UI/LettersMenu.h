#pragma once

#include "UI/MenuScreen.h"

#include <glm/vec2.hpp>

#include <memory>
#include <string>
#include <string_view>

namespace Abomination::UI
{
    // The letters of the story (Assets/UI/Letters.rml): the page of one letter, a sheet of old paper written by hand, over
    // the level standing still, blurred and dark, as behind the pause menu. The sheet flies out of the place it was opened
    // from (its picture in the hint of a letter found) and grows into the middle of the screen; its text shows after it.
    // Esc, Enter, a click on BACK, B and A of a gamepad close it, at any moment.
    class LettersMenu final : public MenuScreen
    {
    public:
        // Loads the document into the context, hidden. If it cannot be loaded, the menu stays empty and a warning is logged.
        [[nodiscard]] static std::unique_ptr<LettersMenu> Load(Rml::Context& context, const std::string& documentPath);

        // Opens a letter: text as its file has it (see FormatLetterText), flying out of the point from (pixels of the
        // screen).
        void ShowLetter(std::string_view text, glm::vec2 from);
        // Takes the letters off the screen at once.
        void Close();

        // Once per frame while shown, with the real time of the frame.
        void Update(float deltaTime);

        // Any key that acts closes the letter.
        void GoBack() override;
        void PressSelected() override;

        // How far the dark behind the letter has come, 0..1 (as PauseMenu::GetDarkening).
        [[nodiscard]] float GetDarkening() const noexcept;

        // Whether the player closed the letters since the last call, once: the application goes on with the game.
        [[nodiscard]] bool TakeClosing();

    private:
        LettersMenu() = default;

        void Act(int itemIndex) override;
        // The flight of the sheet and its text.
        void UpdatePage(float deltaTime) override;

        Rml::Element* m_sheet = nullptr;
        Rml::Element* m_text = nullptr;

        // Where the sheet flies out of, and the seconds since it began to.
        glm::vec2 m_from{0.0f};
        float m_timeShown = 0.0f;
        bool m_isClosed = false;
    };
}
