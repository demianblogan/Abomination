#pragma once

#include "Renderer/OpenGL/GLBuffer.h"

#include <glm/vec4.hpp>

#include <entt/entt.hpp>

#include <cstddef>
#include <span>
#include <vector>

namespace Abomination::Renderer
{
    // How much the light of every fire of the level differs this frame from the steady light it was baked at, as Lit.frag
    // reads it (see FireBuffer): rgb its color times (intensity now - steady intensity), w unused (a vec4 keeps the C++
    // array and the GLSL array the same, byte for byte, in std430).
    //
    // Why a difference: the lightmap already holds every fire at its steady light. Its layer in the lightmap of the fires
    // (see Baking::BakedFires) is the light it gives a luxel as a white fire of intensity 1, shadows included, so
    // layer * difference is what the luxel gains or loses this frame. A fire 20% brighter adds a fifth of its baked light.
    //
    // fires: the entities of the fires of the level in the order of their numbers (see World::Level::GetFireLights); each
    // has a Renderer::Light and a Renderer::Flicker. flickers is cleared first, its memory reused.
    void GatherFireFlickers(const entt::registry& registry, std::span<const entt::entity> fires,
                            std::vector<glm::vec4>& flickers);

    // The flicker of the fires of the frame in video memory: a shader storage buffer Lit.frag reads (see
    // FiresStorageBinding), filled once per frame like the light buffer. Requires a current OpenGL context. Move-only.
    class FireBuffer
    {
    public:
        // A vertex names a fire in one byte, and 255 means none (see MeshVertex::fires).
        static constexpr std::size_t MaximumFireCount = 255;

        FireBuffer();

        // Gathers the flicker of the fires (see GatherFireFlickers), copies it into the buffer and connects it to the
        // binding the shader reads. Returns how many fires it holds.
        int Upload(const entt::registry& registry, std::span<const entt::entity> fires);

    private:
        GLBuffer m_buffer;
        std::vector<glm::vec4> m_flickers;
    };
}
