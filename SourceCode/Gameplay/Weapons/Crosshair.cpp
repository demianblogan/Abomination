#include "Gameplay/Weapons/Crosshair.h"

#include <glm/geometric.hpp>

#include <cmath>

namespace Abomination::Gameplay
{
    float CalculateSpreadRadiusOnScreen(float spreadAngle, float verticalFOV, float screenHeight)
    {
        // Half the screen height covers tan(verticalFOV / 2); the cone covers tan(spreadAngle) of it. Example: a spread
        // of 4 degrees with a field of view of 60 degrees on a 1080 pixel screen: tan(4) / tan(30) = 0.121, times 540 is
        // 65 pixels.
        return std::tan(spreadAngle) / std::tan(verticalFOV * 0.5f) * (screenHeight * 0.5f);
    }

    glm::vec2 CalculatePelletSpreadOffset(const glm::vec3& direction, const glm::vec3& forward, const glm::vec3& up,
                                          float spreadAngle)
    {
        const float spreadTangent = std::tan(spreadAngle);
        const float depth = glm::dot(direction, forward);
        if (spreadTangent <= 0.0f || depth <= 0.0f)
            return glm::vec2(0.0f);

        // The direction seen on a screen at distance 1 in front of the eyes: its parts to the right and up, divided by
        // its part forward (a perspective division). The edge of the cone is at tan(spreadAngle) from the middle there,
        // so dividing by it gives parts of the radius. Example: 2 degrees right in a cone of 4: tan(2) / tan(4) = 0.5.
        const glm::vec3 right = glm::normalize(glm::cross(forward, up));
        const glm::vec2 onScreen(glm::dot(direction, right) / depth, -glm::dot(direction, up) / depth);
        return onScreen / spreadTangent;
    }
}
