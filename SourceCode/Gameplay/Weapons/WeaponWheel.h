#pragma once

#include "Audio/SoundEvent.h"
#include "Gameplay/Weapons/Ammo.h"
#include "Gameplay/Weapons/WeaponSwitch.h"

#include <entt/entt.hpp>
#include <glm/vec2.hpp>

#include <array>
#include <optional>

namespace Abomination::Gameplay
{
    // The segments of the weapon wheel, round it clockwise from the top: one per weapon the game will have, each always at
    // its own place (the axe at the top, the shotgun next), so the hand learns where every weapon is. The weapons the game
    // does not have yet leave their segments empty.
    inline constexpr int WeaponWheelSegmentCount = 8;

    // What a segment of the wheel holds.
    enum class WeaponWheelSegmentState
    {
        // No weapon there (yet), or one the player has never found: both the same dark empty segment, so the wheel does not
        // tell what is still to come.
        Locked,

        // A weapon that can be taken.
        Ready,

        // A weapon with no ammunition (the axe never runs out), or one found before the level was restarted and not again
        // yet: grey, it cannot be taken.
        Empty,
    };

    // Values a designer tunes.
    struct WeaponWheelSettings
    {
        // How fast the game runs while the wheel is open (1: as usual), so the player has time to choose.
        float slowTimeScale = 0.25f;

        // Seconds for the wheel to open (grow, fade in, slow the game) and to close.
        float openDuration = 0.12f;
        float closeDuration = 0.10f;

        // The pointer: the mouse moves it from the middle of the wheel (in the units of the mouse movement, pixels of an
        // unaccelerated mouse), no farther than pointerReach; inside pointerDeadZone it points at nothing and the choice
        // stays as it is.
        float pointerReach = 60.0f;
        float pointerDeadZone = 20.0f;

        // Seconds for the chosen segment to slide out and light up (and for the one before to go back), and for the
        // segments to appear one after another round the wheel as it opens (from the first to the last).
        float liftDuration = 0.08f;
        float revealDuration = 0.10f;

        // How muffled the world sounds while the wheel is open (0..1, see Audio::AudioEngine::SetMuffle); it also plays
        // slower and lower, as fast as the game runs.
        float muffle = 0.6f;
    };

    // The sound of the wheel (heard as it is: the world is muffled and slowed, it is not): the pointer comes to another
    // segment, its pitch a note of a scale for every segment (see CalculateWheelHoverPitch).
    struct WeaponWheelSounds
    {
        Audio::SoundEventHandle hover;
    };

    // Component of the player: the weapon wheel, open while Q is held. The mouse points at a segment instead of turning
    // the view; letting Q go takes the weapon pointed at.
    struct WeaponWheel
    {
        WeaponWheelSettings settings;
        WeaponWheelSounds sounds;

        bool isOpen = false;

        // 0 closed, 1 open: follows isOpen over openDuration or closeDuration (the drawing and the slowing follow it).
        float openness = 0.0f;

        // Where the mouse has moved the pointer from the middle (x to the right, y down, as on the screen).
        glm::vec2 pointer{0.0f};

        // The segment chosen now: the one pointed at, or, before the pointer leaves the dead zone, that of the weapon in
        // the hands.
        int chosen = 0;

        // Seconds since the chosen segment changed (it slides out and lights up over them) and since the wheel was last
        // closed with a weapon taken (its icon flashes).
        float secondsSinceChoice = 1000.0f;
        float secondsSinceTaken = 1000.0f;

        // How far every segment has slid out and lit up (0..1: only the chosen one goes up to 1), and seconds since the
        // wheel opened (the segments appear one after another over revealDuration).
        std::array<float, WeaponWheelSegmentCount> lifts{};
        float secondsOpen = 0.0f;
    };

    // Where the wheel is drawn on a screen of viewportSize pixels, in pixels: its middle, the radii of its outer and inner
    // edges, and how big one pixel of its pixel art is (the ring is drawn in coarse pixels, like the icons).
    struct WeaponWheelLayout
    {
        glm::vec2 center{0.0f};
        float outerRadius = 0.0f;
        float innerRadius = 0.0f;
        float pixelSize = 1.0f;
    };

    // The wheel in the middle of the screen, 56% of its height across. Its pixel art is 150 pixels from the middle to the
    // outer edge and 64 to the inner one, as the icons of the weapons (64 x 64) fit into a segment.
    inline constexpr float WeaponWheelArtOuterRadius = 150.0f;
    inline constexpr float WeaponWheelArtInnerRadius = 64.0f;
    [[nodiscard]] WeaponWheelLayout CalculateWeaponWheelLayout(glm::vec2 viewportSize) noexcept;

    // The direction from the middle of the wheel to the middle of a segment, on the screen (x to the right, y down).
    [[nodiscard]] glm::vec2 CalculateSegmentDirection(int segment) noexcept;

    // How far (0..1) a segment has appeared as the wheel opens: one after another round it.
    [[nodiscard]] float CalculateSegmentReveal(const WeaponWheel& wheel, int segment) noexcept;

    // The weapon of a segment of the wheel, or nothing for a segment no weapon has yet.
    [[nodiscard]] std::optional<WeaponSlot> FindWeaponOfSegment(int segment) noexcept;

    // The segment of the wheel of a weapon.
    [[nodiscard]] int FindSegmentOfWeapon(WeaponSlot slot) noexcept;

    // The ammunition a weapon uses, or nothing (the axe).
    [[nodiscard]] std::optional<AmmoType> FindAmmoOfWeapon(WeaponSlot slot) noexcept;

    // What a segment holds for the player now (see WeaponWheelSegmentState).
    [[nodiscard]] WeaponWheelSegmentState FindSegmentState(const entt::registry& registry, entt::entity player,
                                                           int segment);

    // The segment the pointer points at: by its direction, the first segment centered at the top, clockwise. Nothing
    // inside the dead zone.
    [[nodiscard]] std::optional<int> FindPointedSegment(glm::vec2 pointer, float deadZone) noexcept;

    // The pitch of the sound of pointing at a segment (1: as recorded): the notes of a major scale going up round the
    // wheel, from the first segment at the top to the eighth an octave higher (twice the pitch).
    [[nodiscard]] float CalculateWheelHoverPitch(int segment) noexcept;

    // How muffled the world sounds now (see WeaponWheelSettings::muffle), growing as the wheel opens.
    [[nodiscard]] float CalculateWeaponWheelMuffle(const WeaponWheel& wheel) noexcept;

    // Once per frame (deltaTime: real seconds, not slowed): opens the wheel while isHeld (Q, and the player may use
    // weapons), moves its pointer by the movement of the mouse and chooses the segment it points at; when Q is let go
    // the weapon chosen is asked for (see RequestWeapon), if it is ready. Returns true in a frame the choice changed.
    // stick: where the right stick of the gamepad is pushed (x to the right, y down, length 0..1): it points at a segment
    // directly; let go, it leaves the choice as it is.
    bool UpdateWeaponWheel(WeaponWheel& wheel, entt::registry& registry, entt::entity player, bool isHeld,
                           glm::vec2 mouseMovement, float deltaTime, glm::vec2 stick = glm::vec2(0.0f));

    // How fast the game runs now (1 as usual, WeaponWheelSettings::slowTimeScale with the wheel open), eased with the
    // opening.
    [[nodiscard]] float CalculateWeaponWheelTimeScale(const WeaponWheel& wheel) noexcept;

    // How blurred the screen behind the wheel is now (0 not at all, 1 fully), eased with the opening.
    [[nodiscard]] float CalculateWeaponWheelBlur(const WeaponWheel& wheel) noexcept;
}
