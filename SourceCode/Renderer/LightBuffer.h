#pragma once

#include "Renderer/OpenGL/GLBuffer.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <entt/entt.hpp>

#include <algorithm>
#include <cstddef>
#include <span>
#include <vector>

namespace Abomination::Renderer
{
    // One light as Lit.frag reads it from the light buffer (struct Light there), in the coordinates of the camera. Four
    // vec4, because the std430 layout of a storage buffer aligns a vec3 like a vec4: packing a number into every w keeps
    // the C++ struct and the GLSL struct the same, byte for byte.
    struct ShaderLight
    {
        // xyz: where the light is; w: its range (meters).
        glm::vec4 positionAndRange{0.0f};

        // xyz: its color times its intensity (linear); w: its type (the value of LightType: 0 point, 1 spot).
        glm::vec4 colorAndType{0.0f};

        // xyz: the direction a spot shines (length 1); w: the cosine of its outer cone angle.
        glm::vec4 directionAndOuterCosine{0.0f};

        // x: the cosine of the inner cone angle of a spot; y: 1 for the light whose shadows are in the shadow map of the
        // frame (see ShadowMap.h), 0 for the others; zw unused.
        glm::vec4 innerCosine{0.0f};
    };
    static_assert(sizeof(ShaderLight) == 64, "ShaderLight must match struct Light of Lit.frag");

    // Collects every light of the registry (Core::Transform + Renderer::Light) as the shader reads it, seen through
    // viewMatrix, into lights (cleared first; its memory is reused, so a frame allocates nothing). A light with a
    // Core::PreviousTransform is placed between its last two ticks like every moving entity (interpolationFactor).
    //
    // The lights that are not static come first, and their number is returned: a face of the level with a lightmap has
    // the static lights baked in, so Lit.frag goes only through those first ones for it. Skipping every static light
    // inside the loop still cost reading it for every pixel: 4 ms a frame with the 18 lights around the chapel.
    //
    // shadowedLight is the light whose shadows the shadow map of the frame holds (entt::null for none): it is marked.
    int GatherShaderLights(const entt::registry& registry, const glm::mat4& viewMatrix, float interpolationFactor,
                           std::vector<ShaderLight>& lights, entt::entity shadowedLight = entt::null);

    // The most lights one model reads (see GatherLampsReaching): more than ever reach one place of the chapel.
    inline constexpr int MaximumLampsPerModel = 16;

    // The lights a model may be lit by, as their places in lights (the list of the light buffer): those whose range
    // reaches the sphere around the model (center and radius, in the coordinates of the lights). The others add nothing
    // to any pixel of the model, but Lit.frag would still go through all of them for every pixel: the weapon in the hands
    // went through the 55 lamps of the level, most of them far away, 2 ms of a laptop a frame. Written into indices in the
    // order of the buffer (the dynamic lights first, so the flashlight is never dropped), at most as many as it holds;
    // returns how many.
    int GatherLampsReaching(std::span<const ShaderLight> lights, const glm::vec3& center, float radius,
                            std::span<int> indices);

    // How many lights the light buffer holds this frame, and how many of them, at its start, are not static (see
    // GatherShaderLights).
    struct LightCounts
    {
        int all = 0;
        int dynamic = 0;
    };

    // The lights of the frame in video memory: a shader storage buffer Lit.frag reads (see LightsStorageBinding). Filled
    // once per frame, before the world is drawn; the weapon in the hands reads the same lights, since it is lit in the
    // coordinates of the same camera. Requires a current OpenGL context. Move-only.
    class LightBuffer
    {
    public:
        // Lit.frag goes through every light for every pixel, so their number is the cost of lighting; far more than a
        // room needs. Beyond that, lights would have to be sorted into tiles of the screen first (Forward+).
        static constexpr std::size_t MaximumLightCount = 256;

        LightBuffer();

        // Gathers the lights (see GatherShaderLights), copies them into the buffer and connects it to the binding the
        // shader reads. Lights beyond MaximumLightCount are left out: static ones first, since they come last.
        LightCounts Upload(const entt::registry& registry, const glm::mat4& viewMatrix, float interpolationFactor,
                           entt::entity shadowedLight = entt::null);

        // The lights uploaded last, as the buffer holds them (to choose the ones that reach a model, see
        // GatherLampsReaching).
        [[nodiscard]] std::span<const ShaderLight> GetLights() const
        {
            return std::span<const ShaderLight>(m_lights).first(std::min(m_lights.size(), MaximumLightCount));
        }

    private:
        GLBuffer m_buffer;
        std::vector<ShaderLight> m_lights;
    };
}
