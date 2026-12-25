#include "Gameplay/Pickups/Pickups.h"

#include "Audio/AudioEngine.h"
#include "Core/Logging/Log.h"
#include "Core/Scene/Name.h"
#include "Core/Scene/Transform.h"
#include "Core/Scene/TransformInterpolation.h"
#include "Gameplay/GameplayState.h"
#include "Gameplay/Pickups/PickupKinds.h"
#include "Gameplay/Player/DamageReaction.h"
#include "Gameplay/Spin.h"
#include "Gameplay/Weapons/WeaponWheel.h"
#include "Physics/CharacterBody.h"
#include "Renderer/Assets/RenderAssets.h"
#include "Renderer/ModelOutline.h"
#include "Renderer/ModelRenderer.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>
#include <string>

namespace Abomination::Gameplay
{
    using Core::LogCategory;
    using Core::LogLevel;

    namespace
    {
        // A slow turn, once in 4 seconds, and a slow rise and fall: 6 cm up and down around the middle of the thing at
        // 60 cm, about the height of the knees.
        constexpr float TurnSpeed = 2.0f * std::numbers::pi_v<float> / 4.0f;
        constexpr float HoverHeight = 0.6f;
        constexpr float BobHeight = 0.06f;
        constexpr float BobPeriod = 2.5f;

        // The box a thing is taken from, over the floor under it: half its width, and its height (meters).
        constexpr float TouchHalfWidth = 0.5f;
        constexpr float TouchHeight = 1.2f;

        // The row of PlacePickupsInFront: how far in front of the player, and how far from each other (the box above is
        // a meter wide: two of them must not be taken in one step).
        constexpr float RowDistance = 3.0f;
        constexpr float RowSpacing = 1.4f;

        void GivePickup(const PickupKind& kind, GameplayState& state, entt::registry& registry, Audio::AudioEngine& audio)
        {
            const auto amount = static_cast<float>(kind.amount);
            switch (kind.effect)
            {
            case PickupEffect::Health:
                HealPlayer(state, registry, audio, amount);
                break;
            case PickupEffect::Armor:
            {
                Armor& armor = registry.get<Armor>(state.player);
                armor.current = std::min(armor.maximum, armor.current + amount);
                audio.Play(state.pickupSounds.armor);
                break;
            }
            case PickupEffect::Shells:
                AddAmmo(registry.get<Ammo>(state.player), AmmoType::Shells, kind.amount);
                audio.Play(state.pickupSounds.shells);
                break;
            case PickupEffect::Shotgun:
                AddAmmo(registry.get<Ammo>(state.player), AmmoType::Shells, kind.amount);
                GiveWeapon(registry.get<WeaponSwitch>(state.player), WeaponSlot::Shotgun);
                audio.Play(state.pickupSounds.shotgun);
                // Found while the wheel is open: it is chosen there too, or letting the wheel go would take the axe again.
                if (WeaponWheel* wheel = registry.try_get<WeaponWheel>(state.player); wheel != nullptr && wheel->isOpen)
                {
                    wheel->chosen = FindSegmentOfWeapon(WeaponSlot::Shotgun);
                    wheel->pointer = glm::vec2(0.0f);
                }
                break;
            case PickupEffect::Letter:
                FindLetter(state.letters);
                audio.Play(state.pickupSounds.letter);
                break;
            case PickupEffect::Flashlight:
                FindFlashlight(state.flashlight);
                audio.Play(state.pickupSounds.flashlight);
                break;
            }
        }
    }

    float CalculatePickupHeight(float time)
    {
        return HoverHeight + BobHeight * std::sin(2.0f * std::numbers::pi_v<float> * time / BobPeriod);
    }

    bool TouchesPickup(const glm::vec3& floor, const glm::vec3& characterCenter, const glm::vec3& characterHalfExtents)
    {
        // Two boxes touch when they overlap along every axis: their middles are closer than their half sizes together.
        const glm::vec3 center = floor + glm::vec3(0.0f, TouchHeight * 0.5f, 0.0f);
        const glm::vec3 reach =
            characterHalfExtents + glm::vec3(TouchHalfWidth, TouchHeight * 0.5f, TouchHalfWidth);
        const glm::vec3 distance = glm::abs(characterCenter - center);
        return distance.x < reach.x && distance.y < reach.y && distance.z < reach.z;
    }

    std::vector<entt::entity> SpawnPickups(entt::registry& registry, Renderer::RenderAssets& assets,
                                           std::span<const World::PickupStart> starts, bool isFlashlightFound)
    {
        std::vector<entt::entity> pickups;
        for (const World::PickupStart& start : starts)
        {
            const std::optional<std::size_t> kindIndex = FindPickupKind(start.className);
            if (!kindIndex.has_value())
            {
                Core::Log::Write(LogCategory::World, LogLevel::Warning, "Unknown pickup {} skipped", start.className);
                continue;
            }
            const PickupKind& kind = GetPickupKinds()[*kindIndex];
            if (isFlashlightFound && kind.effect == PickupEffect::Flashlight)
                continue;

            // A model is centered on its origin when it is loaded, so it turns around its own middle.
            const Renderer::ModelHandle model =
                assets.LoadModel(std::string(kind.modelPath), Core::AssetLifetime::Level);
            const glm::vec3 modelSize = assets.models.Get(model).size;
            const float longestSide = std::max({modelSize.x, modelSize.y, modelSize.z});

            // A meter further along the floor is about a third of a turn of the bobbing later.
            const Pickup pickup{.kind = *kindIndex,
                                .floor = start.origin,
                                .bobTime = std::abs(start.origin.x + start.origin.z) * BobPeriod / 3.0f};
            const Core::Transform transform{
                .position = start.origin + glm::vec3(0.0f, CalculatePickupHeight(pickup.bobTime), 0.0f),
                .rotation = glm::angleAxis(start.yaw, Core::WorldUp),
                .scale = glm::vec3(longestSide > 0.0f ? kind.size / longestSide : 1.0f),
            };

            const entt::entity entity = registry.create();
            registry.emplace<Core::Name>(entity, std::string(kind.name));
            registry.emplace<Core::Transform>(entity, transform);
            registry.emplace<Core::PreviousTransform>(entity, Core::PreviousTransform{.value = transform});
            registry.emplace<Pickup>(entity, pickup);
            registry.emplace<Spin>(entity, Spin{.axis = Core::WorldUp, .speed = TurnSpeed});
            registry.emplace<Renderer::ModelRenderer>(entity, Renderer::ModelRenderer{
                .model = model,
                .shaderProgram = assets.shaders.Load("Shaders/Lit"),
            });
            registry.emplace<Renderer::ModelOutline>(entity, Renderer::ModelOutline{.color = kind.outlineColor});
            pickups.push_back(entity);
        }
        return pickups;
    }

    std::vector<World::PickupStart> PlacePickupsInFront(const glm::vec3& playerFeet, float yaw)
    {
        std::vector<std::string_view> classNames;
        for (const PickupKind& kind : GetPickupKinds())
            classNames.push_back(kind.className);
        return PlacePickupsInFront(playerFeet, yaw, classNames, RowDistance, RowSpacing);
    }

    std::vector<World::PickupStart> PlacePickupsInFront(const glm::vec3& playerFeet, float yaw,
                                                        std::span<const std::string_view> classNames, float distance,
                                                        float spacing)
    {
        // Forward and to the right along the floor for the yaw of the view (0: -Z, positive: to the left).
        const glm::vec3 forward(-std::sin(yaw), 0.0f, -std::cos(yaw));
        const glm::vec3 right(std::cos(yaw), 0.0f, -std::sin(yaw));

        std::vector<World::PickupStart> starts;
        const float middle = (static_cast<float>(classNames.size()) - 1.0f) * 0.5f;
        for (std::size_t index = 0; index < classNames.size(); ++index)
            starts.push_back({.className = std::string(classNames[index]),
                              .origin = playerFeet + forward * distance +
                                        right * ((static_cast<float>(index) - middle) * spacing),
                              // Facing the player.
                              .yaw = yaw + glm::pi<float>()});
        return starts;
    }

    void DestroyPickups(entt::registry& registry, std::span<const entt::entity> pickups)
    {
        // The taken ones are gone already.
        for (const entt::entity entity : pickups)
            if (registry.valid(entity))
                registry.destroy(entity);
    }

    void UpdatePickups(GameplayState& state, entt::registry& registry, Audio::AudioEngine& audio, float tickDuration)
    {
        const glm::vec3 playerCenter = registry.get<Core::Transform>(state.player).position;
        const glm::vec3 playerHalfExtents(registry.get<Physics::CharacterBody>(state.player).halfExtents);

        for (const auto [entity, pickup, transform] : registry.view<Pickup, Core::Transform>().each())
        {
            pickup.bobTime += tickDuration;
            transform.position = pickup.floor + glm::vec3(0.0f, CalculatePickupHeight(pickup.bobTime), 0.0f);

            const PickupKind& kind = GetPickupKinds()[pickup.kind];
            if (!TouchesPickup(pickup.floor, playerCenter, playerHalfExtents) ||
                !CanTakePickup(kind, registry.get<Health>(state.player), registry.get<Armor>(state.player),
                               registry.get<Ammo>(state.player), registry.get<WeaponSwitch>(state.player)))
                continue;

            GivePickup(kind, state, registry, audio);
            state.lastPickups[static_cast<std::size_t>(state.pickupCount) % state.lastPickups.size()] = pickup.kind;
            ++state.pickupCount;
            StartVibration(state.vibration, VibrationEvent::Pickup);
            Core::Log::Write(LogCategory::World, LogLevel::Info, "Picked up: {}", kind.name);

            // EnTT allows destroying the entity the view is at now (only that one).
            registry.destroy(entity);
        }
    }
}
