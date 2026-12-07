#pragma once

#include "Core/Scene/Transform.h"

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <entt/entt.hpp>

namespace Abomination::Gameplay
{
    struct GameplayState;

    // How the flashlight shines and follows the view.
    struct FlashlightSettings
    {
        // Where it is held relative to the eyes (meters: +X right, +Y up, -Z forward): to the left of them, as if clipped to
        // the left shoulder. Not at the eyes: the shadows it throws would lie exactly behind what throws them, hidden; from
        // the side they show. On the left: the weapon in the hands is on the right, outside its cone, so a light a hand's
        // width from the weapon does not burn it white.
        glm::vec3 offset{-0.22f, -0.02f, -0.05f};

        // How fast its beam catches up with the view (1 / seconds): every second the angle left between them shrinks
        // e^-followSpeed times. 12: after a quick turn the beam lags a few frames behind and swings after the view, as a
        // light in a hand would.
        float followSpeed = 12.0f;

        // The light (see Renderer::Light): a warm white, at 1 m as bright as 2 suns (falling off with the square of the
        // distance: at 5 m a twelfth of the sun), up to 25 m. The cone: full inside 12 degrees from the axis, faded out at
        // 25.
        glm::vec3 color{1.0f, 0.93f, 0.8f};
        float intensity = 6.0f;
        float range = 25.0f;
        float innerConeAngle = 0.20943951f;
        float outerConeAngle = 0.43633231f;
    };

    // The flashlight of the player: a spot light that throws shadows (see Renderer::Light::castsShadows), turned on and off
    // with a key. It is a convention of the genre, found on the second level (the catacombs); on the first one it is still
    // in the hands of the player for now. An entity with a Renderer::Light like the muzzle flash, made when first turned
    // on; while it is off it has no Light, so it costs nothing (no shadow map is drawn either).
    struct Flashlight
    {
        FlashlightSettings settings;
        entt::entity entity = entt::null;
        bool isOn = false;

        // Where the beam points now (in the world), following the view (see FlashlightSettings::followSpeed).
        glm::quat aim{1.0f, 0.0f, 0.0f, 0.0f};
    };

    // Turns the flashlight on (its beam at once where the view looks) or off.
    void ToggleFlashlight(GameplayState& state);

    // Once per frame: places the flashlight by eyes (the view between the last two ticks, as the muzzle flash) and turns
    // its beam after the view (deltaTime, seconds). A dead player's light goes out.
    void UpdateFlashlight(GameplayState& state, entt::registry& registry, const Core::Transform& eyes, float deltaTime);

    // The direction the beam turns towards the view this frame: from aim towards target, as much of the way as followSpeed
    // asks over deltaTime (seconds). Exposed for the tests.
    [[nodiscard]] glm::quat FollowView(const glm::quat& aim, const glm::quat& target, float followSpeed, float deltaTime);
}
