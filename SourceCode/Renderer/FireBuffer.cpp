#include "Renderer/FireBuffer.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/Fire.h"
#include "Renderer/Light.h"
#include "Renderer/OpenGL/ShaderInterface.h"

#include <glad/gl.h>

#include <algorithm>

namespace Abomination::Renderer
{
    void GatherFireFlickers(const entt::registry& registry, std::span<const entt::entity> fires,
                            std::vector<glm::vec4>& flickers)
    {
        flickers.clear();
        for (const entt::entity fire : fires)
        {
            // A fire whose entity has gone (or never flickered) keeps its steady light: no difference.
            const Light* light = registry.valid(fire) ? registry.try_get<Light>(fire) : nullptr;
            const Flicker* flicker = registry.valid(fire) ? registry.try_get<Flicker>(fire) : nullptr;
            if (light == nullptr || flicker == nullptr)
            {
                flickers.emplace_back(0.0f);
                continue;
            }

            flickers.emplace_back(light->color * (light->intensity - flicker->baseIntensity), 0.0f);
        }
    }

    FireBuffer::FireBuffer()
        : m_buffer(GLBuffer::CreateDynamic(MaximumFireCount * sizeof(glm::vec4)))
    {}

    int FireBuffer::Upload(const entt::registry& registry, std::span<const entt::entity> fires)
    {
        PROFILE_ZONE();

        GatherFireFlickers(registry, fires, m_flickers);
        const std::size_t count = std::min(m_flickers.size(), MaximumFireCount);
        if (count > 0)
            m_buffer.Update(std::as_bytes(std::span<const glm::vec4>(m_flickers).first(count)));

        // Connected even without fires: the shader declares the buffer and must find one at its binding.
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, FiresStorageBinding, m_buffer.GetID());

        return static_cast<int>(count);
    }
}
