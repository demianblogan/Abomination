#pragma once

#include "Input/Gamepad.h"
#include "UI/GameOptions.h"

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include <entt/entt.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <memory>
#include <optional>
#include <string>

namespace Rml
{
    class Context;
    class Element;
    class ElementDocument;
}

namespace Abomination::Gameplay
{
    struct GameplayState;
    struct FoundHint;
    struct CrosshairSettings;
    struct HitMarkerSettings;
}

namespace Abomination::UI
{
    // A button to press, for the device in use: the name of a key or of a button of the mouse (empty: none is bound), or the
    // kind of the gamepad, whose button is drawn.
    struct ButtonPrompt
    {
        std::string key;
        std::optional<Input::GamepadKind> gamepad;
    };

    // The HUD (Assets/UI/HUD.rml): health and armor in the bottom left corner, the ammunition of the weapon in the bottom
    // right, the crosshair with its hit markers in the middle. It reacts to what happens to the player:
    //   - a blow: a red vignette (stronger for a bigger blow), a shake of the health and armor, and an arc around the
    //     crosshair pointing to where the blow came from, which keeps pointing there while the player turns;
    //   - healing: a light green vignette, the stronger the more it gives;
    //   - something picked up: the number it adds to jumps and flashes green; the ammunition comes up for a moment also with
    //     the axe in the hands;
    //   - low health: the health (its icon and number) pulses with every beat of the heart;
    //   - a press of Fire without ammunition: the ammunition blinks twice;
    //   - the flashlight on: its icon above the ammunition;
    //   - a letter or the flashlight found: its picture and the button that opens it or turns it on, in the top right
    //     corner for a few seconds.
    // Shown while the player is controlled and alive.
    //
    // The numbers reach the document through a data model of RmlUi ("hud"): the document writes {{health}}, and the HUD
    // only tells RmlUi when a number changed. Everything that moves every frame is moved and colored directly. The HUD
    // notices events by the counts the game keeps (Gameplay::DamageReaction, Weapon::hitCount, ...): it remembers the
    // counts it has seen and reacts when one grows.
    class HUD
    {
    public:
        // Creates the data model and loads the document into the context. If the document cannot be loaded, the HUD
        // stays empty (a warning is logged) and the game goes on. On the heap, because the data model keeps the addresses
        // of its values: the HUD must never move.
        [[nodiscard]] static std::unique_ptr<HUD> Load(Rml::Context& context, const std::string& documentPath);

        // Once per frame, before the context updates. viewportSize in pixels, deltaTime in seconds.
        void Update(const Gameplay::GameplayState& gameplay, const entt::registry& registry, glm::vec2 viewportSize,
                    float deltaTime);

        // What the Gameplay options let the HUD show: the counters, the crosshair and its color, the hit markers, the red
        // vignette of a blow (a pain effect).
        void SetGameplayOptions(const GameplayOptions& options);

        // The buttons the hints of a letter and of the flashlight found name (see UpdateHints).
        void SetLetterPrompt(const ButtonPrompt& prompt);
        void SetFlashlightPrompt(const ButtonPrompt& prompt);
        // The middle of the picture of the hint, in pixels of the screen: the letter opened flies out of it.
        [[nodiscard]] glm::vec2 GetLetterHintPlace() const;

        // Hides the HUD outside the level (in the menu), instead of Update.
        void Hide();

    private:
        // An arc of the damage direction: where the blow came from (a direction in the world) and how long ago.
        struct DamageArc
        {
            Rml::Element* element = nullptr;
            glm::vec3 direction{0.0f};
            float age = 1000.0f;
        };

        // An icon with its number that flashes when something picked up adds to it: the element, and how long ago.
        struct Counter
        {
            Rml::Element* element = nullptr;
            float secondsSinceGain = 1000.0f;
        };

        // A dot of a pellet that hit: where it flew inside the circle (in parts of its radius, see
        // Gameplay::CalculatePelletSpreadOffset), so it stays there while the circle pulses, and how long ago.
        struct PelletDot
        {
            Rml::Element* element = nullptr;
            glm::vec2 offset{0.0f};
            float age = 1000.0f;
        };

        // A corner mark of the shotgun: the element turned to its diagonal, and its two arms, each a dark outline under a
        // light bar.
        struct Corner
        {
            Rml::Element* element = nullptr;
            std::array<Rml::Element*, 2> outlines{};
            std::array<Rml::Element*, 2> bars{};
        };

        // The hint of something found: all of it, its picture, its line with the button, the name of a key or the drawn D-pads
        // (Xbox, PlayStation); the key shown now, and its place from the top (0, or 1 under another hint).
        struct Hint
        {
            Rml::Element* element = nullptr;
            Rml::Element* icon = nullptr;
            Rml::Element* press = nullptr;
            Rml::Element* key = nullptr;
            std::array<Rml::Element*, 2> pads{};
            std::string shownKey;
            int place = 0;
            bool isShown = false;
        };

        // The numbers and the counts of the game this frame.
        void UpdateValues(const Gameplay::GameplayState& gameplay, const entt::registry& registry);

        // The reactions to blows, healing, heartbeats and empty clicks.
        void UpdateReactions(const Gameplay::GameplayState& gameplay, const entt::registry& registry,
                             glm::vec2 viewportSize, float deltaTime);

        // The flashes of the counters: started by what was picked up since the last frame, then dying away.
        void UpdateGains(const Gameplay::GameplayState& gameplay, float deltaTime);

        // Colors a counter by its flash (isLow: its number is red otherwise). Returns how much bigger it is now (0: not).
        static float UpdateCounterFlash(const Counter& counter, bool isLow);

        // Turns every arc of the damage direction towards its blow, as seen from where the player looks now (yaw,
        // radians), at radius pixels from the middle of the screen.
        void UpdateDamageArcs(float yaw, float radius, float deltaTime);

        // Moves the parts of the crosshair: the circle of circleRadius pixels (hidden unless isCircleShown), the dot, and
        // either the corners and the pellet dots of the shotgun (isShotgun) or the line markers of the axe. pixelsPerDp
        // turns the sizes of the settings (dp) into pixels.
        void UpdateCrosshair(const Gameplay::GameplayState& gameplay, const entt::registry& registry, float circleRadius,
                             bool isCircleShown, bool isShotgun, float pixelsPerDp, float deltaTime);

        // Places the corner marks of the shotgun on the diagonals of the circle of circleRadius pixels, thrown out by the
        // spring of a kill, or hides them.
        void UpdateCorners(const Gameplay::CrosshairSettings* settings, float circleRadius, float pixelsPerDp);

        // The color of the crosshair the options chose, as opaque as the tuned one (tuned in Player.settings).
        [[nodiscard]] glm::vec4 GetCrosshairColor(const glm::vec4& tuned) const;

        // Places the dots of the pellets that hit inside the circle of circleRadius pixels, fading them out.
        void UpdatePelletDots(const Gameplay::CrosshairSettings& settings, bool isShown, float circleRadius,
                              float pixelsPerDp, float deltaTime);

        // The weapon wheel over its ring (the ring itself is drawn by Renderer::WeaponWheelRenderer): the icons of the
        // weapons in their segments, the numbers of their keys, the ammunition of the chosen weapon in the middle. Hides
        // the crosshair while it is open.
        void UpdateWeaponWheel(const Gameplay::GameplayState& gameplay, const entt::registry& registry,
                               glm::vec2 viewportSize);

        // The hints of what was found: they slide in from the right as they fade in, one that comes while the other is seen
        // under it.
        void UpdateHints(const Gameplay::GameplayState& gameplay);
        static void UpdateHint(Hint& hint, const Hint& other, const Gameplay::FoundHint& state);

        [[nodiscard]] static Hint FindHint(Rml::ElementDocument& document, const std::string& name);
        static void SetPrompt(Hint& hint, const ButtonPrompt& prompt);

        // Places the four lines of a marker secondsSinceStart after it began, or hides them (settings nullptr).
        void UpdateMarker(const Gameplay::HitMarkerSettings* settings, float secondsSinceStart, float circleRadius,
                          float pixelsPerDp);

        Rml::ElementDocument* m_document = nullptr;
        Rml::DataModelHandle m_model;

        // The values the document shows (bound to the data model).
        int m_health = 0;
        int m_armor = 0;
        int m_ammo = 0;
        int m_lowHealth = 0;
        Rml::String m_ammoIcon;

        Rml::Element* m_damageVignette = nullptr;
        Rml::Element* m_healVignette = nullptr;
        Rml::Element* m_leftCounters = nullptr;
        Rml::Element* m_rightCounters = nullptr;
        Rml::Element* m_flashlightIcon = nullptr;
        Counter m_healthCounter;
        Counter m_armorCounter;
        Counter m_ammoCounter;
        Rml::Element* m_crosshairCircle = nullptr;
        Rml::Element* m_crosshairDot = nullptr;
        std::array<Rml::Element*, 4> m_markers{};
        std::array<DamageArc, 4> m_damageArcs{};
        Rml::Element* m_crosshair = nullptr;

        Hint m_letterHint;
        Hint m_flashlightHint;

        // The Gameplay options (see SetGameplayOptions).
        GameplayOptions m_gameplayOptions;
        std::array<Corner, 4> m_corners{};
        std::array<PelletDot, 12> m_pelletDots{};
        std::size_t m_nextPelletDot = 0;

        // The weapon wheel: all of it, the icon and the number of every segment (no icon where there is no weapon),
        // the ammunition in the middle with its icon and number.
        Rml::Element* m_wheel = nullptr;
        std::array<Rml::Element*, 8> m_wheelIcons{};
        std::array<Rml::Element*, 8> m_wheelNumbers{};
        Rml::Element* m_wheelAmmo = nullptr;
        Rml::Element* m_wheelAmmoIcon = nullptr;
        Rml::Element* m_wheelAmmoNumber = nullptr;
        std::size_t m_nextDamageArc = 0;

        // The counts of the game already seen. Unseen at first, so nothing flashes when the HUD first appears.
        bool m_hasSeenCounts = false;
        int m_seenDamageCount = 0;
        int m_seenHealCount = 0;
        int m_seenHeartbeatCount = 0;
        int m_seenEmptyClickCount = 0;
        int m_seenHitCount = 0;
        int m_seenKillCount = 0;
        int m_seenShotCount = 0;
        int m_seenPickupCount = 0;

        // How strong the vignettes are now (0 to 1), how long ago the shake, the blinking and the last hit and kill
        // markers started, and how far through its beat the pulse is (1 at the beat, then down to 0).
        float m_damageVignetteStrength = 0.0f;
        float m_healVignetteStrength = 0.0f;
        float m_secondsSinceShake = 1000.0f;
        float m_secondsSinceEmptyClick = 1000.0f;
        float m_heartPulse = 0.0f;
        float m_secondsSinceHit = 1000.0f;
        float m_secondsSinceKill = 1000.0f;

        // How far the corners are thrown out by a kill (dp) and how fast that changes.
        float m_cornerKick = 0.0f;
        float m_cornerKickVelocity = 0.0f;

        // The pulse of the circle after a shot: how much wider it is (a part of its radius) and how fast that changes.
        float m_pulse = 0.0f;
        float m_pulseVelocity = 0.0f;
    };
}
