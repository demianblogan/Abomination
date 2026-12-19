#pragma once

#include "Renderer/Camera/View.h"
#include "Renderer/Fog.h"
#include "Renderer/LevelSunShadow.h"
#include "Renderer/OpenGL/GLShaderProgram.h"
#include "Renderer/OpenGL/GLTexture.h"

#include <glm/vec3.hpp>

#include <expected>
#include <filesystem>
#include <optional>
#include <string>

namespace Abomination::Renderer
{
    class SceneFramebuffer;

    // The beams of the sun in the fog, for every pixel (SunShafts.comp): every pixel of a picture of half the size of the
    // scene each way (a quarter on a video card built into the processor, see Apply) walks from the eyes to what it sees
    // through the shadow of the sun of the level, the noise of its steps blurred away between texels of about the same
    // depth, and the beams are added over the scene. The fog volume
    // (FogVolume) keeps the rest of the light of the fog; in its cells, 12 pixels wide, a sharp edge of a beam showed as
    // a grid of squares at a middle distance.
    //
    // After the world, the water, the sky and the effects, before the screen reflections take the picture and before the
    // weapon. Requires a current OpenGL context. Move-only.
    class SunShafts
    {
    public:
        // How far the beams reach (meters of depth in front of the eyes): the same as ShaftReach of FogVolume.comp.
        static constexpr float Reach = 60.0f;

        // Loads the compute shader from its file. On failure the compiler log.
        [[nodiscard]] static std::expected<SunShafts, std::string> Create(const std::filesystem::path& shaderPath);

        // Adds the beams of the frame seen through view to the scene: the fog of the frame, lit by the sun (towardsSun,
        // length 1; fogSunLight its light in the fog on the scale of the probes, see LightProbeVolume) through
        // levelSunShadow, with the phase forwardScattering and shaftStrength of the sun in the beams (see ShadowSettings).
        // The beams are walked in a picture divisor times smaller than the scene each way: 2, or 4 on a video card built
        // into the processor (the Intel laptop: 1.5 ms instead of 2.9, and no difference seen, the beams are soft anyway).
        // With keepsBeams the beams walked in an earlier frame are only added again (a still scene, see StillScene), if
        // they were walked at this size.
        void Apply(SceneFramebuffer& scene, const View& view, const Fog& fog, const LevelSunShadow& levelSunShadow,
                   const glm::vec3& towardsSun, const glm::vec3& fogSunLight, float forwardScattering,
                   float shaftStrength, int divisor, bool keepsBeams = false);

    private:
        explicit SunShafts(GLShaderProgram program) noexcept;

        GLShaderProgram m_program;

        // The beams at a half (or a quarter) of the size of the scene (rgb their light, a the depth of the texel), and the
        // same once blurred across: the blur down writes back into the first.
        std::optional<GLTexture> m_shafts;
        std::optional<GLTexture> m_blurred;
    };
}
