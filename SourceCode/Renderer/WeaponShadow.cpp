#include "Renderer/WeaponShadow.h"

#include "Renderer/Light.h"

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace Abomination::Renderer
{
    namespace
    {
        // How bright a color looks (the luminance of linear sRGB): green the most, blue the least.
        float CalculateLuminance(const glm::vec3& color)
        {
            return glm::dot(color, glm::vec3(0.2126f, 0.7152f, 0.0722f));
        }

        // The brightness of the light of a lamp at point, as ReachLight of Lit.frag computes it: 1 / distance^2,
        // brought to 0 at its range, inside the cone of a spot. towardsLight is set to the direction to the lamp.
        float CalculateLampBrightness(const ShaderLight& light, const glm::vec3& point, glm::vec3& towardsLight)
        {
            // The same nearest distance as MinimumLightDistanceSquared of Lit.frag.
            constexpr float MinimumDistanceSquared = 0.01f;

            const glm::vec3 toLight = glm::vec3(light.positionAndRange) - point;
            const float distanceSquared = glm::dot(toLight, toLight);
            const float range = light.positionAndRange.w;
            if (distanceSquared >= range * range || distanceSquared <= 0.0f)
                return 0.0f;
            towardsLight = toLight / std::sqrt(distanceSquared);

            const float ratioSquared = distanceSquared / (range * range);
            const float window = std::clamp(1.0f - ratioSquared * ratioSquared, 0.0f, 1.0f);
            float falloff = window * window / std::max(distanceSquared, MinimumDistanceSquared);
            if (light.colorAndType.w == static_cast<float>(LightType::Spot))
            {
                const float cosine = glm::dot(glm::vec3(light.directionAndOuterCosine), -towardsLight);
                const float outer = light.directionAndOuterCosine.w;
                const float inner = light.innerCosine.x;
                const float t = std::clamp((cosine - outer) / std::max(inner - outer, 1e-4f), 0.0f, 1.0f);
                falloff *= t * t * (3.0f - 2.0f * t);
            }
            return CalculateLuminance(glm::vec3(light.colorAndType)) * falloff;
        }
    }

    std::optional<WeaponShadowLight> ChooseWeaponShadowLight(std::span<const ShaderLight> lights, int firstLight,
                                                             const glm::vec3& point, const glm::vec3& sunLight,
                                                             const glm::vec3& towardsSun, std::optional<int> previous)
    {
        // Every candidate with its brightness; the light of the frame before counts WeaponShadowSwitchFactor times more,
        // so another one takes its place only when it is that much brighter.
        std::optional<WeaponShadowLight> best;
        float bestBrightness = 0.0f;
        const auto consider = [&](float brightness, const glm::vec3& towardsLight, int lightIndex) {
            if (previous == lightIndex)
                brightness *= WeaponShadowSwitchFactor;
            if (brightness > bestBrightness)
            {
                bestBrightness = brightness;
                best = WeaponShadowLight{.towardsLight = towardsLight, .lightIndex = lightIndex};
            }
        };

        consider(CalculateLuminance(sunLight), towardsSun, WeaponShadowFromSun);
        for (std::size_t index = static_cast<std::size_t>(std::max(firstLight, 0)); index < lights.size(); ++index)
        {
            glm::vec3 towardsLight(0.0f);
            const float brightness = CalculateLampBrightness(lights[index], point, towardsLight);
            if (brightness > 0.0f)
                consider(brightness, towardsLight, static_cast<int>(index));
        }
        return best;
    }

    glm::mat4 CalculateWeaponShadowMatrix(const glm::vec3& center, float radius, const glm::vec3& towardsLight)
    {
        // The eye of the map twice the radius towards the light, looking at the middle; it sees from the radius in front
        // of it to three radii, the whole sphere. Its up is any direction not along the light.
        const glm::vec3 up = std::abs(towardsLight.y) < 0.99f ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
        const glm::mat4 view = glm::lookAt(center + towardsLight * (2.0f * radius), center, up);
        const glm::mat4 projection = glm::ortho(-radius, radius, -radius, radius, radius, 3.0f * radius);
        return projection * view;
    }
}
