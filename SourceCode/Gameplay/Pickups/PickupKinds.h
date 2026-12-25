#pragma once

#include "Gameplay/Characters/Armor.h"
#include "Gameplay/Characters/Health.h"
#include "Gameplay/Weapons/Ammo.h"
#include "Gameplay/Weapons/WeaponSwitch.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

// What can be picked up in the game, and what each thing gives. Only numbers and rules: the things in the level are in
// Pickups.h.
namespace Abomination::Gameplay
{
    // What a pickup gives to the player.
    enum class PickupEffect
    {
        Health,  // amount of health, up to the maximum.
        Armor,   // amount of armor, up to the maximum.
        Shells,  // amount of shells for the shotgun, up to the maximum.
        Shotgun, // The shotgun, with amount of shells in it.
        Letter,  // A letter of the story: nothing to carry, something to read.
        Flashlight, // The flashlight, kept until a new campaign (see Flashlight::isFound).
    };

    struct PickupKind
    {
        // The class of the entity in the map, and the name in the registry.
        std::string_view className;
        std::string_view name;

        // Its model, and how long the longest side of the model is in the game (meters): the model is drawn as much
        // bigger or smaller as that takes.
        std::string_view modelPath;
        float size = 0.4f;

        PickupEffect effect = PickupEffect::Health;
        int amount = 0;

        // The color of the line around it (sRGB, see Renderer::ModelOutline): what it is, told from afar.
        glm::vec3 outlineColor{1.0f};
    };

    // Every kind there is, in the order they are laid out by PlacePickupsInFront.
    [[nodiscard]] std::span<const PickupKind> GetPickupKinds();

    // The number of the kind of a class of the map in GetPickupKinds; none if there is no such kind.
    [[nodiscard]] std::optional<std::size_t> FindPickupKind(std::string_view className);

    // Whether the player has any use for it: health at full health stays where it lies, as in Quake, so it is there when
    // it is needed. A weapon the player has stays too. A dead player takes nothing.
    [[nodiscard]] bool CanTakePickup(const PickupKind& kind, const Health& health, const Armor& armor, const Ammo& ammo,
                                     const WeaponSwitch& weapons);
}
