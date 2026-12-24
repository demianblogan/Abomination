#include "Gameplay/Weapons/WeaponWheel.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace Abomination::Gameplay
{
    std::optional<WeaponSlot> FindWeaponOfSegment(int segment) noexcept
    {
        // The segments are the slots in their order (the keys 1, 2, ...); those past the last slot are for weapons to come.
        if (segment < 0 || segment >= static_cast<int>(WeaponSlotCount))
            return std::nullopt;
        return static_cast<WeaponSlot>(segment);
    }

    int FindSegmentOfWeapon(WeaponSlot slot) noexcept
    {
        return static_cast<int>(slot);
    }

    std::optional<AmmoType> FindAmmoOfWeapon(WeaponSlot slot) noexcept
    {
        switch (slot)
        {
            case WeaponSlot::Shotgun:
                return AmmoType::Shells;
            case WeaponSlot::Axe:
                break;
        }
        return std::nullopt;
    }

    WeaponWheelSegmentState FindSegmentState(const entt::registry& registry, entt::entity player, int segment)
    {
        const std::optional<WeaponSlot> slot = FindWeaponOfSegment(segment);
        const auto* weaponSwitch = registry.try_get<WeaponSwitch>(player);
        if (!slot.has_value() || weaponSwitch == nullptr || !weaponSwitch->known[static_cast<std::size_t>(*slot)])
            return WeaponWheelSegmentState::Locked;
        if (!HasWeapon(*weaponSwitch, *slot))
            return WeaponWheelSegmentState::Empty;
        const std::optional<AmmoType> ammoType = FindAmmoOfWeapon(*slot);
        const auto* ammo = registry.try_get<Ammo>(player);
        if (ammoType.has_value() && (ammo == nullptr || GetAmmo(*ammo, *ammoType) <= 0))
            return WeaponWheelSegmentState::Empty;
        return WeaponWheelSegmentState::Ready;
    }

    std::optional<int> FindPointedSegment(glm::vec2 pointer, float deadZone) noexcept
    {
        if (glm::length(pointer) <= deadZone)
            return std::nullopt;

        // The angle from the top, clockwise on the screen (y points down): atan2 of x and -y. Half a segment is added so
        // that the first segment spans from half a segment left of the top to half a segment right of it.
        constexpr float SegmentAngle = 2.0f * std::numbers::pi_v<float> / WeaponWheelSegmentCount;
        float angle = std::atan2(pointer.x, -pointer.y) + SegmentAngle * 0.5f;
        if (angle < 0.0f)
            angle += 2.0f * std::numbers::pi_v<float>;
        return static_cast<int>(angle / SegmentAngle) % WeaponWheelSegmentCount;
    }

    bool UpdateWeaponWheel(WeaponWheel& wheel, entt::registry& registry, entt::entity player, bool isHeld,
                           glm::vec2 mouseMovement, float deltaTime, glm::vec2 stick)
    {
        // How far the stick must be pushed to point at a segment: springing back to the middle it passes the small pushes,
        // and must not choose anything on the way.
        constexpr float PointingPush = 0.6f;

        const WeaponWheelSettings& settings = wheel.settings;
        WeaponSwitch* weaponSwitch = registry.try_get<WeaponSwitch>(player);
        wheel.secondsSinceChoice += deltaTime;
        wheel.secondsSinceTaken += deltaTime;

        bool hasChoiceChanged = false;
        if (isHeld && weaponSwitch != nullptr)
        {
            // Opening: the pointer in the middle, the weapon asked for last chosen.
            if (!wheel.isOpen)
            {
                wheel.isOpen = true;
                wheel.pointer = glm::vec2(0.0f);
                wheel.chosen = FindSegmentOfWeapon(weaponSwitch->wanted);
                wheel.secondsSinceChoice = 1000.0f;
                wheel.lifts = {};
                wheel.lifts[static_cast<std::size_t>(wheel.chosen)] = 1.0f;
            }

            // The pointer goes where the mouse moves it, no farther than its reach: turning the mouse back the other way
            // then answers at once.
            wheel.pointer += mouseMovement;
            const float length = glm::length(wheel.pointer);
            if (length > settings.pointerReach)
                wheel.pointer *= settings.pointerReach / length;

            // The stick is a pointer already: where it is pushed, there the pointer is.
            if (glm::length(stick) >= PointingPush)
                wheel.pointer = stick * settings.pointerReach;

            if (const std::optional<int> pointed = FindPointedSegment(wheel.pointer, settings.pointerDeadZone);
                pointed.has_value() && *pointed != wheel.chosen)
            {
                wheel.chosen = *pointed;
                wheel.secondsSinceChoice = 0.0f;
                hasChoiceChanged = true;
            }
        }
        else if (wheel.isOpen)
        {
            // Closing: the weapon chosen is taken, if it is there and has ammunition.
            wheel.isOpen = false;
            const std::optional<WeaponSlot> slot = FindWeaponOfSegment(wheel.chosen);
            if (weaponSwitch != nullptr && slot.has_value() &&
                FindSegmentState(registry, player, wheel.chosen) == WeaponWheelSegmentState::Ready)
            {
                RequestWeapon(*weaponSwitch, *slot);
                wheel.secondsSinceTaken = 0.0f;
            }
        }

        // The chosen segment slides out, the others back.
        const float liftStep = deltaTime / std::max(settings.liftDuration, 1e-3f);
        for (int segment = 0; segment < WeaponWheelSegmentCount; ++segment)
        {
            float& lift = wheel.lifts[static_cast<std::size_t>(segment)];
            lift = std::clamp(lift + (segment == wheel.chosen ? liftStep : -liftStep), 0.0f, 1.0f);
        }
        wheel.secondsOpen = wheel.isOpen ? wheel.secondsOpen + deltaTime : 0.0f;

        const float duration = wheel.isOpen ? settings.openDuration : settings.closeDuration;
        const float step = deltaTime / std::max(duration, 1e-3f);
        wheel.openness = std::clamp(wheel.openness + (wheel.isOpen ? step : -step), 0.0f, 1.0f);
        return hasChoiceChanged;
    }

    namespace
    {
        // Smoothstep of the openness: what follows it starts and stops softly, not at a constant rate.
        float EaseOpenness(const WeaponWheel& wheel) noexcept
        {
            return wheel.openness * wheel.openness * (3.0f - 2.0f * wheel.openness);
        }
    }

    float CalculateWeaponWheelTimeScale(const WeaponWheel& wheel) noexcept
    {
        return 1.0f + (wheel.settings.slowTimeScale - 1.0f) * EaseOpenness(wheel);
    }

    float CalculateWeaponWheelBlur(const WeaponWheel& wheel) noexcept
    {
        return EaseOpenness(wheel);
    }

    float CalculateWeaponWheelMuffle(const WeaponWheel& wheel) noexcept
    {
        return wheel.settings.muffle * EaseOpenness(wheel);
    }

    float CalculateWheelHoverPitch(int segment) noexcept
    {
        // The steps of a major scale in semitones (do re mi fa sol la si do). A semitone is a twelfth of an octave, and
        // an octave doubles the pitch, so a step of n semitones multiplies it by 2^(n / 12): 7 (sol) is 1.498.
        constexpr std::array<int, WeaponWheelSegmentCount> Semitones = {0, 2, 4, 5, 7, 9, 11, 12};
        const auto index = static_cast<std::size_t>(std::clamp(segment, 0, WeaponWheelSegmentCount - 1));
        return std::exp2(static_cast<float>(Semitones[index]) / 12.0f);
    }

    WeaponWheelLayout CalculateWeaponWheelLayout(glm::vec2 viewportSize) noexcept
    {
        constexpr float HeightShare = 0.28f;
        const float outerRadius = viewportSize.y * HeightShare;
        const float pixelSize = outerRadius / WeaponWheelArtOuterRadius;
        return {
            .center = viewportSize * 0.5f,
            .outerRadius = outerRadius,
            .innerRadius = WeaponWheelArtInnerRadius * pixelSize,
            .pixelSize = pixelSize,
        };
    }

    glm::vec2 CalculateSegmentDirection(int segment) noexcept
    {
        // The first segment up (-y on the screen), the next ones clockwise.
        const float angle = 2.0f * std::numbers::pi_v<float> * static_cast<float>(segment) / WeaponWheelSegmentCount;
        return {std::sin(angle), -std::cos(angle)};
    }

    float CalculateSegmentReveal(const WeaponWheel& wheel, int segment) noexcept
    {
        if (!wheel.isOpen)
            return 1.0f;
        // Each segment starts a little after the one before it and takes half the reveal to appear.
        const float duration = std::max(wheel.settings.revealDuration, 1e-3f);
        const float start = duration * 0.5f * static_cast<float>(segment) / WeaponWheelSegmentCount;
        return std::clamp((wheel.secondsOpen - start) / (duration * 0.5f), 0.0f, 1.0f);
    }
}
