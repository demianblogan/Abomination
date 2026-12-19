#include "Renderer/AmbientOcclusion.h"

#include "Core/Logging/Log.h"
#include "Core/Profiling/ProfileZone.h"
#include "Renderer/OpenGL/GPUProfileZone.h"
#include "Renderer/OpenGL/ShaderInterface.h"
#include "Renderer/SceneFramebuffer.h"

#include <glad/gl.h>
#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <utility>

namespace Abomination::Renderer
{
    namespace
    {
        // The size of a work group of both compute shaders (local_size_x and local_size_y).
        constexpr int WorkGroupSize = 8;

        // The directions across the screen and the steps along each side. The noise of the pattern turns them differently
        // in every pixel of a 4 x 4 block, and the blur averages the block, so every patch looks at 2 x 16 = 32
        // directions. 3 directions of 6 steps in every pixel of the scene looked the same at twice the cost.
        constexpr int DirectionCount = 2;
        constexpr int StepCount = 4;

        // A texture of one level, of width x height, read without filtering by default (the shaders pick their texels
        // themselves, and blending two depths of different surfaces would make a depth of neither).
        GLuint CreateTexture(GLenum format, int width, int height, const char* name, GLint filter = GL_NEAREST)
        {
            GLuint textureID = 0;
            glCreateTextures(GL_TEXTURE_2D, 1, &textureID);
            glTextureStorage2D(textureID, 1, format, width, height);
            glTextureParameteri(textureID, GL_TEXTURE_MIN_FILTER, filter);
            glTextureParameteri(textureID, GL_TEXTURE_MAG_FILTER, filter);
            glTextureParameteri(textureID, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTextureParameteri(textureID, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glObjectLabel(GL_TEXTURE, textureID, -1, name);
            return textureID;
        }
    }

    int CalculateAmbientOcclusionSize(int sceneSize) noexcept
    {
        return (sceneSize + 1) / 2;
    }

    std::expected<AmbientOcclusion, std::string> AmbientOcclusion::Create(const std::filesystem::path& occlusionPath,
                                                                         const std::filesystem::path& blurPath)
    {
        std::expected<GLShaderProgram, std::string> occlusion = GLShaderProgram::CreateComputeFromFile(occlusionPath);
        if (!occlusion.has_value())
            return std::unexpected(occlusion.error());
        std::expected<GLShaderProgram, std::string> blur = GLShaderProgram::CreateComputeFromFile(blurPath);
        if (!blur.has_value())
            return std::unexpected(blur.error());
        return AmbientOcclusion(std::move(*occlusion), std::move(*blur));
    }

    AmbientOcclusion::AmbientOcclusion(GLShaderProgram occlusionProgram, GLShaderProgram blurProgram) noexcept
        : m_occlusionProgram(std::move(occlusionProgram))
        , m_blurProgram(std::move(blurProgram))
    {}

    AmbientOcclusion::AmbientOcclusion(AmbientOcclusion&& other) noexcept
        : m_occlusionProgram(std::move(other.m_occlusionProgram))
        , m_blurProgram(std::move(other.m_blurProgram))
        , m_framebufferID(std::exchange(other.m_framebufferID, 0))
        , m_depthTextureID(std::exchange(other.m_depthTextureID, 0))
        , m_noisyTextureID(std::exchange(other.m_noisyTextureID, 0))
        , m_resultTextureID(std::exchange(other.m_resultTextureID, 0))
        , m_width(std::exchange(other.m_width, 0))
        , m_height(std::exchange(other.m_height, 0))
    {}

    AmbientOcclusion& AmbientOcclusion::operator=(AmbientOcclusion&& other) noexcept
    {
        if (this != &other)
        {
            Release();
            m_occlusionProgram = std::move(other.m_occlusionProgram);
            m_blurProgram = std::move(other.m_blurProgram);
            m_framebufferID = std::exchange(other.m_framebufferID, 0);
            m_depthTextureID = std::exchange(other.m_depthTextureID, 0);
            m_noisyTextureID = std::exchange(other.m_noisyTextureID, 0);
            m_resultTextureID = std::exchange(other.m_resultTextureID, 0);
            m_width = std::exchange(other.m_width, 0);
            m_height = std::exchange(other.m_height, 0);
        }
        return *this;
    }

    AmbientOcclusion::~AmbientOcclusion()
    {
        Release();
    }

    void AmbientOcclusion::Release() noexcept
    {
        // glDelete* functions ignore the ID 0, so a moved-from object needs no special check.
        glDeleteFramebuffers(1, &m_framebufferID);
        glDeleteTextures(1, &m_depthTextureID);
        glDeleteTextures(1, &m_noisyTextureID);
        glDeleteTextures(1, &m_resultTextureID);
        m_framebufferID = m_depthTextureID = m_noisyTextureID = m_resultTextureID = 0;
        m_width = m_height = 0;
    }

    void AmbientOcclusion::CreateTextures(int width, int height)
    {
        Release();

        // The depth as the scene's (32-bit float), and the occlusion with the depth in front of the eyes, two half floats.
        m_depthTextureID = CreateTexture(GL_DEPTH_COMPONENT32F, width, height, "Ambient occlusion depth");
        m_noisyTextureID = CreateTexture(GL_RG16F, width, height, "Ambient occlusion noisy");
        // The result is read blended by Lit.frag first (see ReadAmbientOcclusion), and its texels picked one by one only
        // where the blend mixes two surfaces.
        m_resultTextureID = CreateTexture(GL_RG16F, width, height, "Ambient occlusion", GL_LINEAR);

        // Only a depth attachment: no color is drawn.
        glCreateFramebuffers(1, &m_framebufferID);
        glNamedFramebufferTexture(m_framebufferID, GL_DEPTH_ATTACHMENT, m_depthTextureID, 0);
        glNamedFramebufferDrawBuffer(m_framebufferID, GL_NONE);
        glNamedFramebufferReadBuffer(m_framebufferID, GL_NONE);
        if (glCheckNamedFramebufferStatus(m_framebufferID, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            Core::Log::Write(Core::LogCategory::Renderer, Core::LogLevel::Error,
                             "Ambient occlusion framebuffer is incomplete");

        m_width = width;
        m_height = height;
    }

    bool AmbientOcclusion::Update(const entt::registry& registry, const View& view, float interpolationFactor,
                                  const RenderAssets& assets, const SystemShaders& systemShaders,
                                  const RenderSettings& settings, const SceneLighting& lighting, SkinningBuffer& skinning,
                                  int sceneWidth, int sceneHeight, RenderStatistics& statistics,
                                  const SceneFramebuffer* prepassScene)
    {
        PROFILE_ZONE();
        PROFILE_GPU_ZONE("Ambient occlusion");

        // Called by the other Update with the framebuffer of the depth bound and cleared, at the current size.
        const auto drawSceneDepth = [&] {
            if (prepassScene != nullptr)
            {
                // Each pixel of the half takes the depth of one of the 2 x 2 pixels of the scene it covers: drawn at half
                // the size the scene too would give one depth per pixel, sampled half a pixel of the scene apart.
                prepassScene->CopyDepthTo(m_framebufferID, m_width, m_height);
            }
            statistics += DrawSceneDepth(registry, view, interpolationFactor, assets, systemShaders, settings, lighting,
                                         skinning, prepassScene != nullptr);
        };
        return Update(drawSceneDepth, view.projectionMatrix, settings.ambientOcclusion.radius, settings, sceneWidth,
                      sceneHeight);
    }

    bool AmbientOcclusion::Update(const std::function<void()>& drawDepth, const glm::mat4& projection, float radius,
                                  const RenderSettings& settings, int sceneWidth, int sceneHeight)
    {
        if (!settings.ambientOcclusion.isEnabled || sceneWidth <= 0 || sceneHeight <= 0)
            return false;
        const int width = CalculateAmbientOcclusionSize(sceneWidth);
        const int height = CalculateAmbientOcclusionSize(sceneHeight);

        if (width != m_width || height != m_height)
            CreateTextures(width, height);

        // 1. The depth of the scene (or of the weapon). The depth mask must allow the clearing.
        glBindFramebuffer(GL_FRAMEBUFFER, m_framebufferID);
        glViewport(0, 0, width, height);
        glDepthMask(GL_TRUE);
        glClear(GL_DEPTH_BUFFER_BIT);
        drawDepth();
        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        // 2. The occlusion of every pixel. A meter 1 m in front of the eyes spans (height / 2) * projection[1][1] pixels:
        // projection[1][1] is 1 / tan(half the vertical field of view), and the screen is 2 such tangents high there.
        const float pixelsPerMeter = static_cast<float>(height) * 0.5f * projection[1][1];
        const GLuint groupsX = static_cast<GLuint>((width + WorkGroupSize - 1) / WorkGroupSize);
        const GLuint groupsY = static_cast<GLuint>((height + WorkGroupSize - 1) / WorkGroupSize);

        m_occlusionProgram.Use();
        glBindTextureUnit(AmbientOcclusionDepthTextureUnit, m_depthTextureID);
        glBindImageTexture(AmbientOcclusionImageUnit, m_noisyTextureID, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RG16F);
        // glm keeps a matrix column by column: [column][row], so p32 (row 2 of column 3) is [3][2].
        m_occlusionProgram.SetUniform(OcclusionProjectionUniform,
                                      glm::vec4(projection[0][0], projection[1][1], projection[2][2], projection[3][2]));
        m_occlusionProgram.SetUniform(OcclusionPixelsPerMeterUniform, pixelsPerMeter);
        m_occlusionProgram.SetUniform(OcclusionRadiusUniform, std::max(radius, 0.005f));
        m_occlusionProgram.SetUniform(OcclusionDirectionCountUniform, DirectionCount);
        m_occlusionProgram.SetUniform(OcclusionStepCountUniform, StepCount);
        glDispatchCompute(groupsX, groupsY, 1);

        // The blur reads what was just written: the barrier makes it wait until the writing is done.
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT);

        // 3. The pattern blurred away.
        m_blurProgram.Use();
        glBindTextureUnit(AmbientOcclusionNoisyTextureUnit, m_noisyTextureID);
        glBindImageTexture(AmbientOcclusionImageUnit, m_resultTextureID, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RG16F);
        glDispatchCompute(groupsX, groupsY, 1);
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT);
        return true;
    }

    void AmbientOcclusion::BindTexture(std::uint32_t unit) const
    {
        glBindTextureUnit(unit, m_resultTextureID);
    }

    void AmbientOcclusion::BindDepthTexture(std::uint32_t unit) const
    {
        glBindTextureUnit(unit, m_depthTextureID);
    }
}
