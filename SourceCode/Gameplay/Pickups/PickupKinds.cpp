#include "Gameplay/Pickups/PickupKinds.h"

#include <array>
#include <cstddef>

namespace Abomination::Gameplay
{
    namespace
    {
        // The colors of the lines around them: red for health, green for armor, orange for ammunition, yellow for weapons,
        // the white of paper for a letter, the cold white of a bulb for the flashlight.
        constexpr glm::vec3 HealthOutline{0.90f, 0.14f, 0.10f};
        constexpr glm::vec3 ArmorOutline{0.28f, 0.80f, 0.22f};
        constexpr glm::vec3 AmmoOutline{0.98f, 0.48f, 0.08f};
        constexpr glm::vec3 WeaponOutline{1.00f, 0.86f, 0.16f};
        constexpr glm::vec3 LetterOutline{0.95f, 0.93f, 0.84f};
        constexpr glm::vec3 FlashlightOutline{0.62f, 0.86f, 1.00f};

        // The more it gives, the larger it is, so its worth is told from afar.
        constexpr std::array Kinds{
            PickupKind{.className = "pickup_health_large",
                       .name = "Health +100",
                       .modelPath = "Models/Pickups/HealthLarge.glb",
                       .size = 0.68f,
                       .effect = PickupEffect::Health,
                       .amount = 100,
                       .outlineColor = HealthOutline},
            PickupKind{.className = "pickup_health_medium",
                       .name = "Health +50",
                       .modelPath = "Models/Pickups/HealthMedium.glb",
                       .size = 0.43f,
                       .effect = PickupEffect::Health,
                       .amount = 50,
                       .outlineColor = HealthOutline},
            PickupKind{.className = "pickup_health_small",
                       .name = "Health +25",
                       .modelPath = "Models/Pickups/HealthSmall.glb",
                       .size = 0.24f,
                       .effect = PickupEffect::Health,
                       .amount = 25,
                       .outlineColor = HealthOutline},
            PickupKind{.className = "pickup_armor_large",
                       .name = "Armor +100",
                       .modelPath = "Models/Pickups/ArmorLarge.glb",
                       .size = 0.72f,
                       .effect = PickupEffect::Armor,
                       .amount = 100,
                       .outlineColor = ArmorOutline},
            PickupKind{.className = "pickup_armor_medium",
                       .name = "Armor +50",
                       .modelPath = "Models/Pickups/ArmorMedium.glb",
                       .size = 0.62f,
                       .effect = PickupEffect::Armor,
                       .amount = 50,
                       .outlineColor = ArmorOutline},
            PickupKind{.className = "pickup_armor_small",
                       .name = "Armor +25",
                       .modelPath = "Models/Pickups/ArmorSmall.glb",
                       .size = 0.56f,
                       .effect = PickupEffect::Armor,
                       .amount = 25,
                       .outlineColor = ArmorOutline},
            PickupKind{.className = "pickup_shells",
                       .name = "Shells +10",
                       .modelPath = "Models/Pickups/Shells.glb",
                       .size = 0.42f,
                       .effect = PickupEffect::Shells,
                       .amount = 10,
                       .outlineColor = AmmoOutline},
            PickupKind{.className = "pickup_shotgun",
                       .name = "Shotgun",
                       .modelPath = "Models/Weapons/Shotgun.glb",
                       .size = 0.95f,
                       .effect = PickupEffect::Shotgun,
                       .amount = 8,
                       .outlineColor = WeaponOutline},
            PickupKind{.className = "pickup_letter",
                       .name = "Letter",
                       .modelPath = "Models/Pickups/Letter.glb",
                       .size = 0.42f,
                       .effect = PickupEffect::Letter,
                       .outlineColor = LetterOutline},
            PickupKind{.className = "pickup_flashlight",
                       .name = "Flashlight",
                       .modelPath = "Models/Pickups/Flashlight.glb",
                       .size = 0.48f,
                       .effect = PickupEffect::Flashlight,
                       .outlineColor = FlashlightOutline},
        };
    }

    std::span<const PickupKind> GetPickupKinds()
    {
        return Kinds;
    }

    std::optional<std::size_t> FindPickupKind(std::string_view className)
    {
        for (std::size_t index = 0; index < Kinds.size(); ++index)
            if (Kinds[index].className == className)
                return index;
        return std::nullopt;
    }

    bool CanTakePickup(const PickupKind& kind, const Health& health, const Armor& armor, const Ammo& ammo,
                       const WeaponSwitch& weapons)
    {
        if (health.current <= 0.0f)
            return false;

        switch (kind.effect)
        {
        case PickupEffect::Health:
            return health.current < health.maximum;
        case PickupEffect::Armor:
            return armor.current < armor.maximum;
        case PickupEffect::Shells:
        {
            const auto shells = static_cast<std::size_t>(AmmoType::Shells);
            return ammo.counts[shells] < ammo.maximums[shells];
        }
        case PickupEffect::Shotgun:
            return !HasWeapon(weapons, WeaponSlot::Shotgun);
        case PickupEffect::Letter:
        case PickupEffect::Flashlight: // Once found, it is not in the level any more (see SpawnPickups).
            return true;
        }
        return false;
    }
}
