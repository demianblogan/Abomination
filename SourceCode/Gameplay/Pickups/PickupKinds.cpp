#include "Gameplay/Pickups/PickupKinds.h"

#include <array>
#include <cstddef>

namespace Abomination::Gameplay
{
    namespace
    {
        // The colors of the lines around them: red for health, green for armor, orange for ammunition, yellow for weapons,
        // the white of paper for a letter.
        constexpr glm::vec3 HealthOutline{0.90f, 0.14f, 0.10f};
        constexpr glm::vec3 ArmorOutline{0.28f, 0.80f, 0.22f};
        constexpr glm::vec3 AmmoOutline{0.98f, 0.48f, 0.08f};
        constexpr glm::vec3 WeaponOutline{1.00f, 0.86f, 0.16f};
        constexpr glm::vec3 LetterOutline{0.95f, 0.93f, 0.84f};

        // The models are stand-ins until their own are made (the props of the level, and the shotgun itself).
        constexpr std::array Kinds{
            PickupKind{.className = "pickup_health_large",
                       .name = "Health +50",
                       .modelPath = "Models/Props/Crate.glb",
                       .size = 0.5f,
                       .effect = PickupEffect::Health,
                       .amount = 50,
                       .outlineColor = HealthOutline},
            PickupKind{.className = "pickup_health_medium",
                       .name = "Health +25",
                       .modelPath = "Models/Props/Lantern.glb",
                       .size = 0.35f,
                       .effect = PickupEffect::Health,
                       .amount = 25,
                       .outlineColor = HealthOutline},
            PickupKind{.className = "pickup_health_small",
                       .name = "Health +10",
                       .modelPath = "Models/Props/Candles.glb",
                       .size = 0.25f,
                       .effect = PickupEffect::Health,
                       .amount = 10,
                       .outlineColor = HealthOutline},
            PickupKind{.className = "pickup_armor_large",
                       .name = "Armor +50",
                       .modelPath = "Models/Props/Barrel.glb",
                       .size = 0.6f,
                       .effect = PickupEffect::Armor,
                       .amount = 50,
                       .outlineColor = ArmorOutline},
            PickupKind{.className = "pickup_armor_medium",
                       .name = "Armor +25",
                       .modelPath = "Models/Props/BarrelLying.glb",
                       .size = 0.5f,
                       .effect = PickupEffect::Armor,
                       .amount = 25,
                       .outlineColor = ArmorOutline},
            PickupKind{.className = "pickup_armor_small",
                       .name = "Armor +10",
                       .modelPath = "Models/Props/Bucket.glb",
                       .size = 0.3f,
                       .effect = PickupEffect::Armor,
                       .amount = 10,
                       .outlineColor = ArmorOutline},
            PickupKind{.className = "pickup_shells",
                       .name = "Shells +10",
                       .modelPath = "Models/Props/Sacks.glb",
                       .size = 0.4f,
                       .effect = PickupEffect::Shells,
                       .amount = 10,
                       .outlineColor = AmmoOutline},
            PickupKind{.className = "pickup_shotgun",
                       .name = "Shotgun",
                       .modelPath = "Models/Weapons/Shotgun.glb",
                       .size = 0.95f,
                       .effect = PickupEffect::Shells,
                       .amount = 8,
                       .outlineColor = WeaponOutline},
            PickupKind{.className = "pickup_letter",
                       .name = "Letter",
                       .modelPath = "Models/Props/Torch.glb",
                       .size = 0.35f,
                       .effect = PickupEffect::Letter,
                       .outlineColor = LetterOutline},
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

    bool CanTakePickup(const PickupKind& kind, const Health& health, const Armor& armor, const Ammo& ammo)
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
        case PickupEffect::Letter:
            return true;
        }
        return false;
    }
}
