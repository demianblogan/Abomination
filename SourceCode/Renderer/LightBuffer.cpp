#include "Renderer/LightBuffer.h"

#include "Core/Profiling/ProfileZone.h"
#include "Core/Scene/Transform.h"
#include "Core/Scene/TransformInterpolation.h"
#include "Renderer/Light.h"
#include "Renderer/OpenGL/ShaderInterface.h"

#include <glad/gl.h>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace Abomination::Renderer
{
    int GatherShaderLights(const entt::registry& registry, const glm::mat4& viewMatrix, float interpolationFactor,
                           std::vector<ShaderLight>& lights, entt::entity shadowedLight)
    {
        lights.clear();
        int dynamicCount = 0;
        const auto view = registry.view<const Core::Transform, const Light>();
        for (const entt::entity entity : view)
        {
            const Light& light = view.get<const Light>(entity);
            const Core::Transform transform = Core::CalculateDrawnTransform(registry, entity, interpolationFactor);

            // A position is moved by the view matrix (w = 1), a direction only turned (w = 0), as in
            // CalculateSceneLighting.
            const glm::vec3 position = glm::vec3(viewMatrix * glm::vec4(transform.position, 1.0f));
            const glm::vec3 direction =
                glm::normalize(glm::vec3(viewMatrix * glm::vec4(transform.rotation * Core::LocalForward, 0.0f)));

            // The shader compares cosines, not angles: the cosine of the angle between two directions is their dot
            // product, so no angle has to be worked out per pixel.
            const ShaderLight shaderLight{
                .positionAndRange = {position, light.range},
                .colorAndType = {light.color * light.intensity, static_cast<float>(light.type)},
                .directionAndOuterCosine = {direction, std::cos(light.outerConeAngle)},
                .innerCosine = {std::cos(light.innerConeAngle), entity == shadowedLight ? 1.0f : 0.0f, 0.0f, 0.0f},
            };

            // A static light goes to the end, a dynamic one right after the dynamic ones before it. Dynamic lights are
            // few (a muzzle flash), so moving the static ones back a place costs next to nothing.
            if (light.isStatic)
                lights.push_back(shaderLight);
            else
                lights.insert(lights.begin() + dynamicCount++, shaderLight);
        }
        return dynamicCount;
    }

    LightBuffer::LightBuffer()
        : m_buffer(GLBuffer::CreateDynamic(MaximumLightCount * sizeof(ShaderLight)))
    {}

    int GatherLampsReaching(std::span<const ShaderLight> lights, const glm::vec3& center, float radius,
                            std::span<int> indices)
    {
        // A light reaches the sphere when its own sphere (its range) and the model's overlap: the distance of their middles
        // is less than the two radii together. A spot is taken by its whole range, its cone aside: a little too many.
        int count = 0;
        for (std::size_t index = 0; index < lights.size() && count < static_cast<int>(indices.size()); ++index)
        {
            const glm::vec4& positionAndRange = lights[index].positionAndRange;
            if (glm::distance(glm::vec3(positionAndRange), center) < positionAndRange.w + radius)
                indices[count++] = static_cast<int>(index);
        }
        return count;
    }

    LightCounts LightBuffer::Upload(const entt::registry& registry, const glm::mat4& viewMatrix,
                                    float interpolationFactor, entt::entity shadowedLight)
    {
        PROFILE_ZONE();

        const int dynamicCount = GatherShaderLights(registry, viewMatrix, interpolationFactor, m_lights, shadowedLight);
        const std::size_t count = std::min(m_lights.size(), MaximumLightCount);
        if (count > 0)
            m_buffer.Update(std::as_bytes(std::span<const ShaderLight>(m_lights).first(count)));

        // Connected even without lights: the shader declares the buffer and must find one at its binding.
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, LightsStorageBinding, m_buffer.GetID());

        const int all = static_cast<int>(count);
        return LightCounts{.all = all, .dynamic = std::min(dynamicCount, all)};
    }
}
