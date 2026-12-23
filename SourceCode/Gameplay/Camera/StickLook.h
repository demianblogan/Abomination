#pragma once

#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>

// Looking around with the right stick of a gamepad. The mouse gives how far the view turns; a stick gives how fast.
namespace Abomination::Gameplay
{
    struct StickLookSettings
    {
        // How fast the view turns with the stick fully pushed (radians per second): to the sides, and up and down, where
        // there is less to see and aiming needs a calmer hand.
        float yawSpeed = glm::radians(190.0f);
        float pitchSpeed = glm::radians(120.0f);

        // How the speed grows with the push: 1 evenly; at 2 half a push turns at a quarter of the speed, so small pushes
        // aim finely.
        float exponent = 2.0f;

        // The stick held at the edge turns faster and faster, to turn round quickly: after boostDelay seconds the speed to
        // the sides grows over boostDuration to this many times yawSpeed.
        float boost = 1.7f;
        float boostDelay = 0.15f;
        float boostDuration = 0.35f;
    };

    struct StickLook
    {
        StickLookSettings settings;

        // Seconds the stick has been held at the edge to a side.
        float secondsAtEdge = 0.0f;
    };

    // How far the view turns in this frame (radians: x to the right, y down, like the movement of the mouse; see
    // TurnByMouse). stick: where it is pushed, the dead zone applied (see Input::Gamepad); deltaTime: real seconds.
    [[nodiscard]] glm::vec2 UpdateStickLook(StickLook& look, glm::vec2 stick, float deltaTime);
}
