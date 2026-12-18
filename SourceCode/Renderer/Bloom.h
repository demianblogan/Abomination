#pragma once

#include "Renderer/OpenGL/GLShaderProgram.h"
#include "Renderer/OpenGL/GLTexture.h"
#include "Renderer/RenderSettings.h"

#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>

namespace Abomination::Renderer
{
    class SceneFramebuffer;

    // Bloom: bright light spreads into a glow around it, as in an eye or a camera lens, whose glass scatters a little of
    // every light around. A flame or the sun in a window, many times brighter than the walls, gets a visible halo; the
    // walls get as little as their light. After the scene, before Present (which mixes the glow into the scene):
    //
    //   down  the scene is shrunk into a chain of levels, each half as large as the one before and blurred on the way
    //         (BloomDownsample.comp): the smaller the level, the wider the blur it holds, measured on the screen
    //   up    from the smallest level up, every level is stretched over the next larger one and added to it
    //         (BloomUpsample.comp): the first level ends as the sum of all the blurs, narrow and wide
    //
    // Jorge Jimenez, "Next Generation Post Processing in Call of Duty: Advanced Warfare" (2014). No threshold of
    // brightness: all the light blooms a little ("physically based" bloom), so nothing starts glowing suddenly at some
    // brightness. Requires a current OpenGL context. Move-only.
    class Bloom
    {
    public:
        // At most this many levels: the first is half the scene, the last 1/64 of it (30 x 17 texels on a 1080p screen),
        // a glow about a tenth of the screen wide. And no level smaller than MinimumLevelSize texels on a side.
        static constexpr int MaxLevelCount = 6;
        static constexpr int MinimumLevelSize = 8;

        // How many levels a chain for a scene of this size gets (its first level is half of it). Needs no OpenGL, tested.
        [[nodiscard]] static int CalculateLevelCount(int sceneWidth, int sceneHeight) noexcept;

        // Loads the two compute shaders from their files. On failure the compiler log.
        [[nodiscard]] static std::expected<Bloom, std::string> Create(const std::filesystem::path& downsampleShaderPath,
                                                                      const std::filesystem::path& upsampleShaderPath);

        // Makes this frame's glow from the scene, after it is drawn. Does nothing while settings are off, unless isNeeded
        // (the chain is the blur of the whole screen behind the weapon wheel too, see SceneFramebuffer::Present). The chain
        // is made at the first frame and made again when the size of the scene changes.
        void Update(const SceneFramebuffer& scene, const BloomSettings& settings, bool isNeeded = false);

        // How many levels the chain has now (0 before the first Update). Level k, after Update, is the sum of the blurs of
        // levels k to the last: divided by their number it is the scene blurred.
        [[nodiscard]] int GetLevelCount() const noexcept;

        // Whether the last Update made a glow (it was on), and the glow for Present: binds the first level of the chain.
        [[nodiscard]] bool HasGlow() const noexcept;
        void BindGlow(std::uint32_t unit) const;

    private:
        Bloom(GLShaderProgram downsampleProgram, GLShaderProgram upsampleProgram) noexcept;

        GLShaderProgram m_downsampleProgram;
        GLShaderProgram m_upsampleProgram;

        // The chain, and the size of the scene it was made for (0 x 0 until the first Update).
        std::optional<GLTexture> m_chain;
        int m_levelCount = 0;
        int m_sceneWidth = 0;
        int m_sceneHeight = 0;

        bool m_hasGlow = false;
    };
}
