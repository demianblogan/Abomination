#pragma once

#include "Renderer/Light.h"
#include "Renderer/OpenGL/GLShaderProgram.h"
#include "Renderer/OpenGL/GLTexture.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <expected>
#include <filesystem>
#include <future>
#include <optional>
#include <string>
#include <vector>

namespace Abomination::Renderer
{
    // The volumetric clouds of the sky: a layer of cloud 1.5 to 3.5 km above the ground, curving down to the horizon with
    // the Earth, cut from 3D noise (see CloudNoise.h), lit by the sun and the sky. A compute shader (Shaders/Clouds.comp)
    // walks through the layer for every direction of the upper half of the sky and keeps what it sees in a map: the light
    // the clouds send towards the eyes and how much of the sky behind them shows through. Sky.frag reads the map.
    //
    // The map does not depend on where the eyes are: the clouds are kilometers away, and a few meters that the player
    // moves change nothing about them. So it is computed in a small part every frame: the texels are taken in blocks of
    // BlockSize x BlockSize, and one texel of every block is computed a frame, a full map in 16 frames (a quarter of a
    // second). The clouds drift slowly with the wind, a fraction of a texel in that time, so the slicing does not show.
    //
    // The map: u = the angle around (azimuth, 0..1 for the whole circle), v = the square root of the height of the
    // direction above the horizon (0 at the horizon, 1 straight up, as the fraction of 90 degrees). The square root gives
    // the horizon more texels: there the clouds are far away, small and crowded together. Move-only.
    class Clouds
    {
    public:
        static constexpr int MapWidth = 1024;
        static constexpr int MapHeight = 384;
        static constexpr int BlockSize = 4;

        // How much of the old value of a texel stays when it is computed again (the rest is the new value). Every walk
        // begins at another place of its first step, so a single walk is grainy; kept over several walks, the grain
        // averages out. 0.75: the clouds drawn are mostly the last 4 walks, a second.
        static constexpr float HistoryWeight = 0.75f;

        // The shadow of the clouds on the ground: a square map of ShadowMapSize x ShadowMapSize texels of ShadowTexelSize
        // meters (2 km) around the eyes, every texel how much of the sun gets through the layer of cloud above that point
        // of the ground. The clouds drift a few meters a frame, and the whole map is computed every frame (a walk of
        // ShadowSteps points for every texel, 65 thousand of them: far less work than the sky).
        static constexpr int ShadowMapSize = 256;
        static constexpr float ShadowTexelSize = 8.0f;

        // Loads the compute shader from its file, creates the map and starts making the noise in the background (0.4 s on
        // 8 cores). Until the noise is made the sky has no clouds. On failure the compiler log.
        [[nodiscard]] static std::expected<Clouds, std::string> Create(const std::filesystem::path& computeShaderPath);

        // Computes this frame's part of the map and the whole shadow on the ground: the clouds carried by the wind for time
        // seconds (since the game started), seen from eyes (the world), lit by sun, between the sky colors horizonColor
        // and topColor (linear). The first frame after the noise is made computes the whole map at once.
        //
        // The clouds stand still in the world, not around the eyes: walking under them, their shadows stay where they
        // are. The sky barely changes with the eyes (a few hundred meters of a level against clouds kilometers away).
        void Update(float time, const glm::vec3& eyes, const Sun& sun, const glm::vec3& horizonColor,
                    const glm::vec3& topColor);

        // Whether the map holds clouds (the noise is made and the whole map computed once), and the map, as Sky.frag reads
        // it (rgb: the light of the clouds; a: how much of the sky behind them shows through).
        [[nodiscard]] bool IsReady() const noexcept;
        [[nodiscard]] const GLTexture& GetMap() const noexcept;

        // The shadow on the ground (r: how much of the sun gets through, 1 clear sky), once IsReady, and the corner of the
        // map with the smallest x and z in the world (meters): the texel of a point p of the ground is
        // (p.xz - corner) / ShadowTexelSize.
        [[nodiscard]] const GLTexture& GetShadowMap() const noexcept;
        [[nodiscard]] glm::vec2 GetShadowCorner() const noexcept;

    private:
        // The texels of the two noise textures (see GenerateCloudShapeNoise and GenerateCloudDetailNoise).
        struct Noise
        {
            std::vector<float> shape;
            std::vector<float> detail;
        };

        Clouds(GLShaderProgram program, GLTexture map, GLTexture shadowMap, std::future<Noise> noise) noexcept;

        GLShaderProgram m_program;
        GLTexture m_map;
        GLTexture m_shadowMap;
        glm::vec2 m_shadowCorner{0.0f};

        // The noise being made in the background, and its textures once it is made.
        std::future<Noise> m_noise;
        std::optional<GLTexture> m_shapeTexture;
        std::optional<GLTexture> m_detailTexture;

        // Which part of the map is computed (see Update) and whether the whole map has been.
        std::uint32_t m_frameIndex = 0;
        bool m_isReady = false;
    };

    // Gives a shader the shadow of the clouds on the ground: binds its map to CloudShadowTextureUnit and sets whether there
    // is one (the uniform hasUniform, bool; none without clouds or before they are ready), the corner of the map
    // (cornerUniform, vec2) and 1 / its size (inverseSizeUniform, float). Lit.frag and FogVolume.comp read it.
    void BindCloudShadow(const GLShaderProgram& program, const Clouds* clouds, std::uint32_t hasUniform,
                         std::uint32_t cornerUniform, std::uint32_t inverseSizeUniform);
}
