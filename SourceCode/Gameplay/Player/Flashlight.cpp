#include "Gameplay/Player/Flashlight.h"

#include "Core/Scene/Name.h"
#include "Gameplay/GameplayState.h"
#include "Gameplay/Player/PlayerDeath.h"
#include "Renderer/Light.h"

#include <cmath>

namespace Abomination::Gameplay
{
    void FindFlashlight(Flashlight& flashlight)
    {
        flashlight.isFound = true;
        BeginHint(flashlight.hint);
    }

    bool ToggleFlashlight(GameplayState& state)
    {
        if (!state.flashlight.isFound || IsPlayerDead(state))
            return false;
        state.flashlight.isOn = !state.flashlight.isOn;
        return true;
    }

    void PutOutFlashlight(GameplayState& state, entt::registry& registry)
    {
        // Without a Light the light buffer does not even hold it, and no shadow map is drawn.
        state.flashlight.isOn = false;
        if (registry.valid(state.flashlight.entity))
            registry.remove<Renderer::Light>(state.flashlight.entity);
    }

    void ForgetFlashlight(GameplayState& state, entt::registry& registry)
    {
        PutOutFlashlight(state, registry);
        state.flashlight.isFound = false;
    }

    glm::quat FollowView(const glm::quat& aim, const glm::quat& target, float followSpeed, float deltaTime)
    {
        // The part of the way covered this frame, 1 - e^(-speed * time): the same lag whatever the frame rate (two frames
        // of 8 ms cover as much as one of 16), unlike a fixed part per frame. slerp turns along the shortest arc between
        // the two directions, at an even speed.
        const float part = 1.0f - std::exp(-followSpeed * deltaTime);
        return glm::normalize(glm::slerp(aim, target, part));
    }

    void UpdateFlashlight(GameplayState& state, entt::registry& registry, const Core::Transform& eyes, float deltaTime)
    {
        Flashlight& flashlight = state.flashlight;
        if (IsPlayerDead(state))
            flashlight.isOn = false;
        if (!flashlight.isOn)
        {
            PutOutFlashlight(state, registry);
            return;
        }

        // The entity may be gone with a level that was replaced; it is made again when needed, its beam where the view
        // looks (turned on, it does not swing in from where it was last switched off).
        const bool isNew = !registry.valid(flashlight.entity) || !registry.all_of<Renderer::Light>(flashlight.entity);
        if (!registry.valid(flashlight.entity))
        {
            flashlight.entity = registry.create();
            registry.emplace<Core::Name>(flashlight.entity, "Flashlight");
            registry.emplace<Core::Transform>(flashlight.entity);
        }
        flashlight.aim = isNew ? eyes.rotation : FollowView(flashlight.aim, eyes.rotation, flashlight.settings.followSpeed,
                                                            deltaTime);

        // Held at the side of the eyes, moving with them at once; only the beam lags (a light Core::LocalForward of its
        // transform shines along).
        Core::Transform& transform = registry.get<Core::Transform>(flashlight.entity);
        transform.position = eyes.position + eyes.rotation * flashlight.settings.offset;
        transform.rotation = flashlight.aim;

        const FlashlightSettings& settings = flashlight.settings;
        registry.emplace_or_replace<Renderer::Light>(flashlight.entity, Renderer::Light{
            .type = Renderer::LightType::Spot,
            .color = settings.color,
            .intensity = settings.intensity,
            .range = settings.range,
            .innerConeAngle = settings.innerConeAngle,
            .outerConeAngle = settings.outerConeAngle,
            .castsShadows = true,
        });
    }
}
