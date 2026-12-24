#include "Gameplay/Camera/StickLook.h"

#include <glm/common.hpp>
#include <glm/exponential.hpp>
#include <glm/geometric.hpp>

namespace Abomination::Gameplay
{
    glm::vec2 UpdateStickLook(StickLook& look, glm::vec2 stick, float deltaTime)
    {
        // How far to a side the stick must be pushed to speed the turning up.
        constexpr float EdgePush = 0.9f;

        const StickLookSettings& settings = look.settings;
        look.secondsAtEdge = glm::abs(stick.x) >= EdgePush ? look.secondsAtEdge + deltaTime : 0.0f;

        const float push = glm::min(glm::length(stick), 1.0f);
        if (push <= 0.0f)
            return glm::vec2(0.0f);

        // The curve bends the length of the push, not each axis: the view turns exactly where the stick points.
        const glm::vec2 speed = stick / glm::length(stick) * glm::pow(push, settings.exponent);

        const float boostDuration = glm::max(settings.boostDuration, 1e-3f);
        const float boostShare = glm::clamp((look.secondsAtEdge - settings.boostDelay) / boostDuration, 0.0f, 1.0f);
        const float boost = glm::mix(1.0f, settings.boost, boostShare);
        return speed * glm::vec2(settings.yawSpeed * boost, settings.pitchSpeed) * deltaTime;
    }
}
