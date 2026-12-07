#include "Renderer/LevelSunShadow.h"

#include "Core/Logging/Log.h"
#include "Core/Profiling/ProfileZone.h"
#include "Renderer/ShadowMap.h"

#include <glad/gl.h>
#include <glm/ext/matrix_transform.hpp>

#include <string_view>
#include <utility>

namespace Abomination::Renderer
{
    namespace
    {
        // A texture of Size x Size for a map: a depth one read with comparison (a sampler2DShadow, as ShadowMap), or a
        // color one read smoothly. Outside the map the border: the farthest depth (nothing in shadow), white (no glass).
        std::uint32_t CreateMapTexture(GLenum format, bool isDepth, std::string_view name)
        {
            GLuint textureID = 0;
            glCreateTextures(GL_TEXTURE_2D, 1, &textureID);
            glTextureStorage2D(textureID, 1, format, LevelSunShadow::Size, LevelSunShadow::Size);
            if (isDepth)
            {
                glTextureParameteri(textureID, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
                glTextureParameteri(textureID, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
            }
            glTextureParameteri(textureID, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTextureParameteri(textureID, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTextureParameteri(textureID, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
            glTextureParameteri(textureID, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
            const float border[4] = {1.0f, 1.0f, 1.0f, 1.0f};
            glTextureParameterfv(textureID, GL_TEXTURE_BORDER_COLOR, border);
            glObjectLabel(GL_TEXTURE, textureID, static_cast<GLsizei>(name.size()), name.data());
            return textureID;
        }

        void CheckFramebuffer(std::uint32_t framebufferID, std::string_view name)
        {
            const GLenum status = glCheckNamedFramebufferStatus(framebufferID, GL_FRAMEBUFFER);
            if (status != GL_FRAMEBUFFER_COMPLETE)
                Core::Log::Write(Core::LogCategory::Renderer, Core::LogLevel::Error,
                                 "{} framebuffer is incomplete (status 0x{:x})", name, status);
        }
    }

    LevelSunShadow::LevelSunShadow(LevelSunShadow&& other) noexcept
        : m_levelFramebufferID(std::exchange(other.m_levelFramebufferID, 0))
        , m_levelDepthID(std::exchange(other.m_levelDepthID, 0))
        , m_glassFramebufferID(std::exchange(other.m_glassFramebufferID, 0))
        , m_glassColorID(std::exchange(other.m_glassColorID, 0))
        , m_glassDepthID(std::exchange(other.m_glassDepthID, 0))
        , m_towardsSun(other.m_towardsSun)
        , m_worldToTexture(other.m_worldToTexture)
    {}

    LevelSunShadow& LevelSunShadow::operator=(LevelSunShadow&& other) noexcept
    {
        if (this != &other)
        {
            Release();
            m_levelFramebufferID = std::exchange(other.m_levelFramebufferID, 0);
            m_levelDepthID = std::exchange(other.m_levelDepthID, 0);
            m_glassFramebufferID = std::exchange(other.m_glassFramebufferID, 0);
            m_glassColorID = std::exchange(other.m_glassColorID, 0);
            m_glassDepthID = std::exchange(other.m_glassDepthID, 0);
            m_towardsSun = other.m_towardsSun;
            m_worldToTexture = other.m_worldToTexture;
        }
        return *this;
    }

    LevelSunShadow::~LevelSunShadow()
    {
        Release();
    }

    void LevelSunShadow::Release() noexcept
    {
        // glDelete* functions ignore the ID 0, so a moved-from object needs no special check.
        glDeleteFramebuffers(1, &m_levelFramebufferID);
        glDeleteFramebuffers(1, &m_glassFramebufferID);
        glDeleteTextures(1, &m_levelDepthID);
        glDeleteTextures(1, &m_glassColorID);
        glDeleteTextures(1, &m_glassDepthID);
        m_levelFramebufferID = m_glassFramebufferID = 0;
        m_levelDepthID = m_glassColorID = m_glassDepthID = 0;
    }

    void LevelSunShadow::Draw(const entt::registry& registry, const RenderAssets& assets, const SystemShaders& systemShaders,
                              const RenderSettings& settings, SkinningBuffer& skinning, const glm::vec3& towardsSun,
                              const glm::vec3& boxMinimum, const glm::vec3& boxMaximum)
    {
        PROFILE_ZONE();

        // Made once: 2048 x 2048, 8 MB for the depth of the level and 8 + 16 MB for the glass, wherever the sun is. 16 bits
        // of depth over the ~200 m between the nearest and the farthest corner of the box: steps of 3 mm, plenty for the fog.
        if (m_levelFramebufferID == 0)
        {
            m_levelDepthID = CreateMapTexture(GL_DEPTH_COMPONENT16, true, "Level sun shadow depth");
            glCreateFramebuffers(1, &m_levelFramebufferID);
            glNamedFramebufferTexture(m_levelFramebufferID, GL_DEPTH_ATTACHMENT, m_levelDepthID, 0);
            glNamedFramebufferDrawBuffer(m_levelFramebufferID, GL_NONE);
            glNamedFramebufferReadBuffer(m_levelFramebufferID, GL_NONE);
            CheckFramebuffer(m_levelFramebufferID, "Level sun shadow");

            // The color the glass lets through: 8 bits a channel are enough for a color between 0 and 1.
            m_glassColorID = CreateMapTexture(GL_RGBA8, false, "Level sun shadow glass color");
            m_glassDepthID = CreateMapTexture(GL_DEPTH_COMPONENT16, true, "Level sun shadow glass depth");
            glCreateFramebuffers(1, &m_glassFramebufferID);
            glNamedFramebufferTexture(m_glassFramebufferID, GL_COLOR_ATTACHMENT0, m_glassColorID, 0);
            glNamedFramebufferTexture(m_glassFramebufferID, GL_DEPTH_ATTACHMENT, m_glassDepthID, 0);
            CheckFramebuffer(m_glassFramebufferID, "Level sun shadow glass");
        }

        // The matrix of the camera of the sun, and the same taken from -1..1 into the 0..1 of the texture (times a half,
        // plus a half; applied from right to left).
        const glm::mat4 shadowMatrix = CalculateBoxSunShadowMatrix(towardsSun, boxMinimum, boxMaximum);
        const glm::mat4 toTexture =
            glm::translate(glm::mat4(1.0f), glm::vec3(0.5f)) * glm::scale(glm::mat4(1.0f), glm::vec3(0.5f));
        m_worldToTexture = toTexture * shadowMatrix;
        m_towardsSun = towardsSun;

        // The level, only its depth; then the glass, its depth and its color over white (where there is no glass, the sun
        // keeps its color). The depth mask must allow the clearing.
        const SceneLighting noLighting;
        const glm::vec3 middle = (boxMinimum + boxMaximum) * 0.5f;
        // A roof above the box (nearer to the sun than its near plane) would be cut off by that plane and let the sun into the
        // hall; with depth clamping it is drawn at the nearest depth instead, and still covers what is under it.
        glDepthMask(GL_TRUE);
        glEnable(GL_DEPTH_CLAMP);
        glViewport(0, 0, Size, Size);
        glBindFramebuffer(GL_FRAMEBUFFER, m_levelFramebufferID);
        glClear(GL_DEPTH_BUFFER_BIT);
        const RenderStatistics level = DrawShadowCasters(registry, shadowMatrix, middle, 0.0f, assets, systemShaders,
                                                         settings, noLighting, skinning, ShadowCasters::StaticLevel);

        glBindFramebuffer(GL_FRAMEBUFFER, m_glassFramebufferID);
        glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        const RenderStatistics glass = DrawShadowCasters(registry, shadowMatrix, middle, 0.0f, assets, systemShaders,
                                                         settings, noLighting, skinning, ShadowCasters::StainedGlass);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glDisable(GL_DEPTH_CLAMP);

        Core::Log::Write(Core::LogCategory::Renderer, Core::LogLevel::Info,
                         "Sun shadow of the level drawn: {} triangles, {} of them glass", level.triangleCount,
                         glass.triangleCount);
    }

    void LevelSunShadow::Bind(std::uint32_t levelDepthUnit, std::uint32_t glassColorUnit, std::uint32_t glassDepthUnit) const
    {
        glBindTextureUnit(levelDepthUnit, m_levelDepthID);
        glBindTextureUnit(glassColorUnit, m_glassColorID);
        glBindTextureUnit(glassDepthUnit, m_glassDepthID);
    }

    bool LevelSunShadow::IsDrawn() const noexcept
    {
        return m_levelFramebufferID != 0;
    }

    const glm::vec3& LevelSunShadow::GetTowardsSun() const noexcept
    {
        return m_towardsSun;
    }

    const glm::mat4& LevelSunShadow::GetWorldToTexture() const noexcept
    {
        return m_worldToTexture;
    }
}
