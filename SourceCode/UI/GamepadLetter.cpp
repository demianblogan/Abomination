#include "UI/GamepadLetter.h"

#include "UI/ControlOptionRows.h"
#include "UI/StyleValues.h"

#include <RmlUi/Core.h>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

namespace Abomination::UI
{
    using Input::GamepadButton;

    namespace
    {
        // The buttons in the picture and the classes of their elements (see Options.rml).
        constexpr std::array<std::pair<GamepadButton, std::string_view>, 16> Parts = {{
            {GamepadButton::LeftStick, "left-stick"},
            {GamepadButton::RightStick, "right-stick"},
            {GamepadButton::DPadUp, "dpad-up"},
            {GamepadButton::DPadDown, "dpad-down"},
            {GamepadButton::DPadLeft, "dpad-left"},
            {GamepadButton::DPadRight, "dpad-right"},
            {GamepadButton::North, "north"},
            {GamepadButton::South, "south"},
            {GamepadButton::West, "west"},
            {GamepadButton::East, "east"},
            {GamepadButton::Start, "start"},
            {GamepadButton::Back, "back"},
            {GamepadButton::LeftTrigger, "left-trigger"},
            {GamepadButton::RightTrigger, "right-trigger"},
            {GamepadButton::LeftShoulder, "left-shoulder"},
            {GamepadButton::RightShoulder, "right-shoulder"},
        }};

        // What the letter says while no row is selected.
        constexpr OptionHint PictureHint = {"GAMEPAD", "Press a button of the gamepad: it lights up here."};

        constexpr float FadeDuration = 0.15f;

        // The ring of the dead zone (dp): around the cap of a stick at 0, wider with every step; and the share of its
        // picture the radius takes (70 of the 80 pixels from the middle to the edge, see Tools/GamepadPictures).
        constexpr float DeadZoneRadius = 27.5f;
        constexpr float DeadZoneRadiusPerStep = 1.1f;
        constexpr float DeadZonePictureShare = 70.0f / 80.0f;

        // The waves shake so many times a second, so far at the full strength (dp).
        constexpr float WaveFrequency = 8.0f;
        constexpr float WaveDistance = 2.5f;

        // Whether the player holds the button, or pushes the stick out of its dead zone.
        bool IsHeld(GamepadButton button, const Input::Gamepad& gamepad)
        {
            if (gamepad.IsButtonHeld(button))
                return true;
            if (button != GamepadButton::LeftStick && button != GamepadButton::RightStick)
                return false;
            // The picture shows the sticks where they are; swapped, the game reads each as the other.
            const bool isReadAsLeft = (button == GamepadButton::LeftStick) != gamepad.AreSticksSwapped();
            return (isReadAsLeft ? gamepad.GetLeftStick() : gamepad.GetRightStick()) != glm::vec2(0.0f);
        }
    }

    bool IsGamepadPartOfRow(GamepadButton button, int row, const GamepadOptions& options)
    {
        if (row < 0 || row >= GamepadRowCount)
            return false;
        const bool isLookStick =
            button == (options.areSticksSwapped ? GamepadButton::LeftStick : GamepadButton::RightStick);
        switch (static_cast<GamepadRow>(row))
        {
            case GamepadRow::Sensitivity:
            case GamepadRow::InvertY:
                return isLookStick;
            case GamepadRow::DeadZone:
            case GamepadRow::SwapSticks:
                return button == GamepadButton::LeftStick || button == GamepadButton::RightStick;
            case GamepadRow::AimAssist:
                return isLookStick || button == GamepadButton::RightTrigger;
            case GamepadRow::Vibration:
                return false;
        }
        return false;
    }

    void GamepadLetter::Find(Rml::ElementDocument& document)
    {
        static_assert(Parts.size() == PartCount);
        m_letter = document.GetElementById("gamepad-letter");
        m_title = document.GetElementById("gamepad-letter-title");
        m_text = document.GetElementById("gamepad-letter-text");
        m_waves = {document.GetElementById("gamepad-waves-left"), document.GetElementById("gamepad-waves-right")};

        constexpr std::array<std::string_view, 2> Ids = {"gamepad-xbox", "gamepad-playstation"};
        for (std::size_t kind = 0; kind < m_pictures.size(); ++kind)
        {
            Picture& picture = m_pictures[kind];
            picture.whole = document.GetElementById(Rml::String(Ids[kind]));
            if (picture.whole == nullptr)
                continue;
            // Only some buttons have a line with words: the rest are nullptr there.
            for (std::size_t part = 0; part < Parts.size(); ++part)
            {
                picture.parts[part] = picture.whole->QuerySelector(std::format(".part.{}", Parts[part].second));
                picture.callouts[part] = picture.whole->QuerySelector(std::format(".call.{}", Parts[part].second));
            }
            picture.stickCaptions = {picture.whole->QuerySelector(".call.left-stick .caption"),
                                     picture.whole->QuerySelector(".call.right-stick .caption")};
            Rml::ElementList rings;
            picture.whole->GetElementsByClassName(rings, "dead-zone");
            for (std::size_t ring = 0; ring < picture.deadZones.size() && ring < rings.size(); ++ring)
                picture.deadZones[ring] = rings[ring];
        }
    }

    void GamepadLetter::Update(bool isShown, int row, const GamepadOptions& options, const Input::Gamepad& gamepad,
                               float deltaTime)
    {
        const float way = deltaTime / FadeDuration;
        m_opacity = std::clamp(m_opacity + (isShown ? way : -way), 0.0f, 1.0f);
        SetOpacity(m_letter, m_opacity);
        // Going away it keeps what it showed.
        if (!isShown)
            return;

        for (std::size_t kind = 0; kind < m_pictures.size(); ++kind)
        {
            const bool isInHands = kind == static_cast<std::size_t>(gamepad.GetKind());
            SetProperty(m_pictures[kind].whole, "display", isInHands ? "block" : "none");
            UpdatePicture(m_pictures[kind], row, options, gamepad);
        }
        m_areCaptionsSwapped = options.areSticksSwapped;
        UpdateWaves(row, options, deltaTime);
        UpdateWords(row);
    }

    void GamepadLetter::UpdatePicture(Picture& picture, int row, const GamepadOptions& options,
                                      const Input::Gamepad& gamepad)
    {
        for (std::size_t part = 0; part < Parts.size(); ++part)
        {
            const GamepadButton button = Parts[part].first;
            const bool isOfRow = IsGamepadPartOfRow(button, row, options);
            const bool isHeld = IsHeld(button, gamepad);
            for (Rml::Element* element : {picture.parts[part], picture.callouts[part]})
                if (element != nullptr)
                {
                    element->SetClass("selected", isOfRow);
                    element->SetClass("held", isHeld);
                }
        }

        if (m_areCaptionsSwapped != options.areSticksSwapped)
            for (std::size_t stick = 0; stick < picture.stickCaptions.size(); ++stick)
                if (picture.stickCaptions[stick] != nullptr)
                    picture.stickCaptions[stick]->SetInnerRML((stick == 0) != options.areSticksSwapped ? "MOVE" : "LOOK");

        // The rings are as wide as the zone, their middles on the middles of the sticks. Example: 4 steps -> a radius of
        // 27.5 + 4 * 1.1 = 31.9 dp, and a picture of 2 * 31.9 / 0.875 = 72.9 dp.
        const bool isDeadZoneShown = row == static_cast<int>(GamepadRow::DeadZone);
        const float radius = DeadZoneRadius + DeadZoneRadiusPerStep * static_cast<float>(options.deadZone);
        const float halfSize = radius / DeadZonePictureShare;
        for (Rml::Element* ring : picture.deadZones)
        {
            SetProperty(ring, "display", isDeadZoneShown ? "block" : "none");
            SetProperty(ring, "width", std::format("{:.1f}dp", halfSize * 2.0f));
            SetProperty(ring, "height", std::format("{:.1f}dp", halfSize * 2.0f));
            SetProperty(ring, "left", std::format("{:.1f}dp", -halfSize));
            SetProperty(ring, "top", std::format("{:.1f}dp", -halfSize));
        }
    }

    void GamepadLetter::UpdateWaves(int row, const GamepadOptions& options, float deltaTime)
    {
        // Paler and calmer with a weaker vibration, gone at 0. Side to side: sin(2 * pi * phase).
        const float strength =
            row == static_cast<int>(GamepadRow::Vibration) ? GetVibrationScale(options.vibration) : 0.0f;
        m_wavePhase = std::fmod(m_wavePhase + deltaTime * WaveFrequency, 1.0f);
        const float offset = WaveDistance * strength * std::sin(m_wavePhase * 2.0f * 3.14159265f);
        for (Rml::Element* waves : m_waves)
        {
            SetOpacity(waves, strength > 0.0f ? 0.3f + 0.7f * strength : 0.0f);
            SetProperty(waves, "transform", std::format("translateX({:.2f}dp)", offset));
        }
    }

    void GamepadLetter::UpdateWords(int row)
    {
        const OptionHint hint = row >= 0 ? GetGamepadRowHint(row) : PictureHint;
        if (hint.title == m_shownTitle || m_title == nullptr || m_text == nullptr)
            return;
        m_title->SetInnerRML(Rml::String(hint.title));
        m_text->SetInnerRML(Rml::String(hint.text));
        m_shownTitle = hint.title;
    }
}
