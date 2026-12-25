#pragma once

#include "UI/LettersJournal.h"
#include "UI/MenuScreen.h"

#include <glm/vec2.hpp>

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace Abomination::UI
{
    // The letters of the story (Assets/UI/Letters.rml), over the level standing still, blurred and dark, as behind the pause
    // menu. Two pages:
    //   The journal: a row of four letters for every episode, those found to be opened, the others grey. The arrows go from
    //                one found to the next (see StepDownJournal), Enter or a click opens it, Esc or BACK closes the journal.
    //   A letter:    a sheet of old paper written by hand. It flies out of the place it was opened from (the picture in the
    //                hint of a letter found, or in the journal) and grows into the middle of the screen; its text shows
    //                after it. Esc, Enter, a click on BACK, B and A of a gamepad close it, at any moment: back to where it
    //                was opened from, the game or the journal.
    class LettersMenu final : public MenuScreen
    {
    public:
        // Loads the document into the context, hidden. If it cannot be loaded, the menu stays empty and a warning is logged.
        [[nodiscard]] static std::unique_ptr<LettersMenu> Load(Rml::Context& context, const std::string& documentPath);

        // Opens a letter: text as its file has it (see FormatLetterText), flying out of the point from (pixels of the
        // screen).
        void ShowLetter(std::string_view text, glm::vec2 from);
        // Opens the journal; the letter read last is selected, or the first one found.
        void ShowJournal(Journal journal);
        // Whether the journal is on the screen (the arrows are its own then).
        [[nodiscard]] bool IsJournalShown() const noexcept;
        // Takes the letters off the screen at once.
        void Close();

        // Once per frame while shown, with the real time of the frame.
        void Update(float deltaTime);

        // On the page of a letter any key that acts closes it.
        void GoBack() override;
        void PressSelected() override;
        void MoveSelection(int step) override;
        void ChangeSelected(int step) override;

        // Back to the game from either page (the Menu button of a gamepad).
        void Resume();

        // How far the dark behind the letter has come, 0..1 (as PauseMenu::GetDarkening).
        [[nodiscard]] float GetDarkening() const noexcept;

        // Whether the player closed the letters since the last call, once: the application goes on with the game.
        [[nodiscard]] bool TakeClosing();

    private:
        LettersMenu() = default;

        void Act(int itemIndex) override;
        // A letter not found cannot be selected; a letter has a glow instead of the fog, and only its picture grows.
        [[nodiscard]] bool IsItemAvailable(int itemIndex) const override;
        [[nodiscard]] bool HasFog(int itemIndex) const override;
        [[nodiscard]] Rml::Element* FindGrowingPart(int itemIndex, float hover, float reveal, float deltaTime) override;
        [[nodiscard]] std::optional<int> FindFirstSelected(MenuPage page) const override;
        // The title and the rows of the journal come and go with its items; the flight of the sheet and its text.
        void UpdatePage(float deltaTime) override;
        void UpdateSheet();

        // Puts a text on the sheet, to fly out of the point from.
        void WriteSheet(std::string_view text, glm::vec2 from);
        // Selects the letter an arrow leads to (empty: BACK).
        void SelectInJournal(std::optional<int> letter);
        // The selected letter; empty for BACK or nothing.
        [[nodiscard]] std::optional<int> GetSelectedLetter() const;

        // The letters found, and the last one opened.
        Journal m_journal;
        std::optional<int> m_lastRead;
        // Whether the letter on the screen was opened from the journal.
        bool m_isFromJournal = false;

        // The parts of the journal that are no items; the picture of every letter and the glow round it.
        Rml::Element* m_title = nullptr;
        std::array<Rml::Element*, Gameplay::StoryEpisodeCount> m_rows{};
        std::array<Rml::Element*, JournalLetterCount> m_icons{};
        std::array<Rml::Element*, JournalLetterCount> m_glows{};

        Rml::Element* m_sheet = nullptr;
        Rml::Element* m_text = nullptr;

        // Seconds since the letters were shown (the dark comes in by it). Where the sheet flies out of, and the seconds since
        // it began to.
        float m_timeShown = 0.0f;
        glm::vec2 m_from{0.0f};
        float m_sheetTime = 0.0f;
        bool m_isClosed = false;
    };
}
