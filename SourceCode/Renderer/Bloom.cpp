#include "Renderer/Bloom.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/OpenGL/GPUProfileZone.h"
#include "Renderer/OpenGL/ShaderInterface.h"
#include "Renderer/SceneFramebuffer.h"

#include <glad/gl.h>
#include <glm/vec2.hpp>

#include <algorithm>
#include <cassert>
#include <utility>

namespace Abomination::Renderer
{
    namespace
    {
        // The size of a work group of both shaders along x and y (local_size_x, local_size_y).
        constexpr int WorkGroupSize = 8;

        // The size of a level: the first is half the scene, each next one half of that, rounded down but never below 1
        // texel, as OpenGL sizes the levels of a mipmap chain.
        int CalculateLevelSize(int size, int level)
        {
            return std::max(size >> level, 1);
        }

        // Runs the shader in use once for every texel of a level width x height, in groups of 8 x 8, rounded up: the
        // shaders skip the invocations past the edge.
        void DispatchOver(int width, int height)
        {
            glDispatchCompute((width + WorkGroupSize - 1) / WorkGroupSize, (height + WorkGroupSize - 1) / WorkGroupSize, 1);
        }
    }

    int Bloom::CalculateLevelCount(int sceneWidth, int sceneHeight) noexcept
    {
        // Levels while the smaller side of the next one still has MinimumLevelSize texels; the first is half the scene.
        int smallerSide = std::min(sceneWidth, sceneHeight) / 2;
        int count = 0;
        while (count < MaxLevelCount && smallerSide >= MinimumLevelSize)
        {
            ++count;
            smallerSide /= 2;
        }
        return count;
    }

    std::expected<Bloom, std::string> Bloom::Create(const std::filesystem::path& downsampleShaderPath,
                                                    const std::filesystem::path& upsampleShaderPath)
    {
        std::expected<GLShaderProgram, std::string> downsampleProgram =
            GLShaderProgram::CreateComputeFromFile(downsampleShaderPath);
        if (!downsampleProgram.has_value())
            return std::unexpected(downsampleProgram.error());
        std::expected<GLShaderProgram, std::string> upsampleProgram =
            GLShaderProgram::CreateComputeFromFile(upsampleShaderPath);
        if (!upsampleProgram.has_value())
            return std::unexpected(upsampleProgram.error());
        return Bloom(std::move(*downsampleProgram), std::move(*upsampleProgram));
    }

    void Bloom::Update(const SceneFramebuffer& scene, const BloomSettings& settings, bool isNeeded)
    {
        PROFILE_ZONE();

        m_hasGlow = settings.isEnabled || isNeeded;
        if (!m_hasGlow)
            return;

        // A chain for the size of the scene (the window, times the render scale).
        if (!m_chain.has_value() || m_sceneWidth != scene.GetWidth() || m_sceneHeight != scene.GetHeight())
        {
            m_sceneWidth = scene.GetWidth();
            m_sceneHeight = scene.GetHeight();
            m_levelCount = CalculateLevelCount(m_sceneWidth, m_sceneHeight);
            if (m_levelCount == 0)
            {
                // A window too small for a glow (minimized to a few pixels).
                m_chain.reset();
                m_hasGlow = false;
                return;
            }
            m_chain = GLTexture::CreateColorChain(m_sceneWidth / 2, m_sceneHeight / 2, m_levelCount);
        }

        PROFILE_GPU_ZONE("Bloom");

        const int firstWidth = m_sceneWidth / 2;
        const int firstHeight = m_sceneHeight / 2;

        // Down: level 0 from the scene, every next level from the one before. The barrier after every step: the next one
        // reads what this one wrote, through a sampler.
        m_downsampleProgram.Use();
        for (int level = 0; level < m_levelCount; ++level)
        {
            if (level == 0)
            {
                scene.BindColorTexture(BloomSourceTextureUnit);
                m_downsampleProgram.SetUniform(BloomSourceLevelUniform, 0);
                m_downsampleProgram.SetUniform(
                    BloomInverseSourceSizeUniform,
                    1.0f / glm::vec2(static_cast<float>(m_sceneWidth), static_cast<float>(m_sceneHeight)));
            }
            else
            {
                m_chain->Bind(BloomSourceTextureUnit);
                m_downsampleProgram.SetUniform(BloomSourceLevelUniform, level - 1);
                m_downsampleProgram.SetUniform(
                    BloomInverseSourceSizeUniform,
                    1.0f / glm::vec2(static_cast<float>(CalculateLevelSize(firstWidth, level - 1)),
                                     static_cast<float>(CalculateLevelSize(firstHeight, level - 1))));
            }
            m_downsampleProgram.SetUniform(BloomIsFirstUniform, level == 0);
            m_chain->BindLevelAsImage(BloomTargetImageUnit, level);
            DispatchOver(CalculateLevelSize(firstWidth, level), CalculateLevelSize(firstHeight, level));
            glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT | GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
        }

        // Up: from the second smallest level to the first, each gets the blurred level below it added.
        m_upsampleProgram.Use();
        m_chain->Bind(BloomSourceTextureUnit);
        for (int level = m_levelCount - 2; level >= 0; --level)
        {
            m_upsampleProgram.SetUniform(BloomSourceLevelUniform, level + 1);
            m_upsampleProgram.SetUniform(BloomInverseSourceSizeUniform,
                                         1.0f / glm::vec2(static_cast<float>(CalculateLevelSize(firstWidth, level + 1)),
                                                          static_cast<float>(CalculateLevelSize(firstHeight, level + 1))));
            m_chain->BindLevelAsImage(BloomTargetImageUnit, level);
            DispatchOver(CalculateLevelSize(firstWidth, level), CalculateLevelSize(firstHeight, level));
            glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT | GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
        }
    }

    int Bloom::GetLevelCount() const noexcept
    {
        return m_levelCount;
    }

    bool Bloom::HasGlow() const noexcept
    {
        return m_hasGlow;
    }

    void Bloom::BindGlow(std::uint32_t unit) const
    {
        assert(m_chain.has_value());
        m_chain->Bind(unit);
    }

    Bloom::Bloom(GLShaderProgram downsampleProgram, GLShaderProgram upsampleProgram) noexcept
        : m_downsampleProgram(std::move(downsampleProgram))
        , m_upsampleProgram(std::move(upsampleProgram))
    {}
}
