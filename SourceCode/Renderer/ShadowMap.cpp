#include "Renderer/ShadowMap.h"

#include "Core/Logging/Log.h"
#include "Core/Scene/Transform.h"

#include <glad/gl.h>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/matrix.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <cassert>
#include <string_view>
#include <utility>

namespace Abomination::Renderer
{
    namespace
    {
        // How much wider than the cone of the light the camera of the shadow map sees (radians): the soft edge of the
        // cone ends exactly at the outer angle, and a pixel there must still find itself in the map.
        constexpr float ShadowConeMargin = 0.05f;
    }

    glm::mat4 CalculateSpotShadowMatrix(const glm::vec3& position, const glm::quat& rotation, float outerConeAngle,
                                        float range)
    {
        // The view from the light: lookAt places the eye at the light, looking along its direction. Its "up" only has to
        // be some direction not along the beam: the up of the light itself is never along its forward.
        const glm::vec3 forward = rotation * Core::LocalForward;
        const glm::vec3 up = rotation * glm::vec3(0.0f, 1.0f, 0.0f);
        const glm::mat4 view = glm::lookAt(position, position + forward, up);

        // A square picture whose field of view (from edge to edge, so twice the angle from the axis) holds the cone. Below
        // 170 degrees: a perspective of 180 would be infinitely wide.
        const float fieldOfView = std::min(2.0f * (outerConeAngle + ShadowConeMargin), glm::radians(170.0f));
        const glm::mat4 projection = glm::perspective(fieldOfView, 1.0f, ShadowNearPlane, std::max(range, 0.1f));
        return projection * view;
    }

    glm::mat4 CalculateSunShadowMatrix(const glm::vec3& center, const glm::vec3& towardsSun, float halfSize, int mapSize)
    {
        // The turn of the camera of the sun: looking from the sun along its rays. Its up is any direction not along them:
        // the north (-Z) for a sun not straight overhead, else +X.
        const glm::vec3 up = std::abs(towardsSun.y) < 0.99f ? glm::vec3(0.0f, 0.0f, -1.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
        const glm::mat4 turn = glm::lookAt(glm::vec3(0.0f), -towardsSun, up);

        // The middle of the area in the turned axes, x and y rounded to whole texels (the area is 2 * halfSize wide over
        // mapSize texels); z is along the rays and needs no rounding. Back into the world, the area keeps its texels on
        // the same places of the ground however the eyes move, and only jumps by whole texels.
        const float texel = 2.0f * halfSize / static_cast<float>(std::max(mapSize, 1));
        glm::vec3 inTurned = glm::vec3(turn * glm::vec4(center, 1.0f));
        inTurned.x = std::floor(inTurned.x / texel) * texel;
        inTurned.y = std::floor(inTurned.y / texel) * texel;
        const glm::vec3 snapped = glm::vec3(glm::inverse(turn) * glm::vec4(inTurned, 1.0f));

        // The eye of the camera SunShadowDepth towards the sun from the middle; it sees twice that far along the rays.
        const glm::mat4 view = glm::lookAt(snapped + towardsSun * SunShadowDepth, snapped, up);
        const glm::mat4 projection = glm::ortho(-halfSize, halfSize, -halfSize, halfSize, 0.0f, 2.0f * SunShadowDepth);
        return projection * view;
    }

    glm::mat4 CalculateBoxSunShadowMatrix(const glm::vec3& towardsSun, const glm::vec3& boxMinimum,
                                          const glm::vec3& boxMaximum)
    {
        // Seen from the sun from beyond the box: the eye past the middle of the box by more than half its diagonal, so every
        // corner is in front of it.
        const glm::vec3 center = (boxMinimum + boxMaximum) * 0.5f;
        const float reach = glm::length(boxMaximum - boxMinimum) * 0.5f + 1.0f;
        const glm::vec3 up = std::abs(towardsSun.y) < 0.99f ? glm::vec3(0.0f, 0.0f, -1.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
        const glm::mat4 view = glm::lookAt(center + towardsSun * reach, center, up);

        // The corners in the axes of that eye: the picture spans their x and y, the depth (along -Z) from the nearest to
        // the farthest.
        glm::vec3 lowest(std::numeric_limits<float>::max());
        glm::vec3 highest(std::numeric_limits<float>::lowest());
        for (int corner = 0; corner < 8; ++corner)
        {
            const glm::vec3 point((corner & 1) != 0 ? boxMaximum.x : boxMinimum.x,
                                  (corner & 2) != 0 ? boxMaximum.y : boxMinimum.y,
                                  (corner & 4) != 0 ? boxMaximum.z : boxMinimum.z);
            const glm::vec3 seen = glm::vec3(view * glm::vec4(point, 1.0f));
            lowest = glm::min(lowest, seen);
            highest = glm::max(highest, seen);
        }
        const glm::mat4 projection = glm::ortho(lowest.x, highest.x, lowest.y, highest.y, -highest.z, -lowest.z);
        return projection * view;
    }

    ShadowMap::ShadowMap(ShadowMap&& other) noexcept
        : m_framebufferID(std::exchange(other.m_framebufferID, 0))
        , m_depthTextureID(std::exchange(other.m_depthTextureID, 0))
        , m_size(std::exchange(other.m_size, 0))
    {}

    ShadowMap& ShadowMap::operator=(ShadowMap&& other) noexcept
    {
        if (this != &other)
        {
            Release();
            m_framebufferID = std::exchange(other.m_framebufferID, 0);
            m_depthTextureID = std::exchange(other.m_depthTextureID, 0);
            m_size = std::exchange(other.m_size, 0);
        }
        return *this;
    }

    ShadowMap::~ShadowMap()
    {
        Release();
    }

    void ShadowMap::Release() noexcept
    {
        // glDelete* functions ignore the ID 0, so a moved-from object needs no special check.
        glDeleteFramebuffers(1, &m_framebufferID);
        glDeleteTextures(1, &m_depthTextureID);
        m_framebufferID = 0;
        m_depthTextureID = 0;
        m_size = 0;
    }

    void ShadowMap::Begin(int size)
    {
        assert(size > 0);
        if (size != m_size)
        {
            Release();
            glCreateTextures(GL_TEXTURE_2D, 1, &m_depthTextureID);
            glTextureStorage2D(m_depthTextureID, 1, GL_DEPTH_COMPONENT32F, size, size);

            // Compare mode: a read through a sampler2DShadow gives "is the depth given nearer than the one stored" (1 lit,
            // 0 in shadow) instead of the depth. With linear filtering the GPU does it for the 4 nearest texels and blends
            // the 4 answers, so the edge of a shadow is already a little soft at no cost.
            glTextureParameteri(m_depthTextureID, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
            glTextureParameteri(m_depthTextureID, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
            glTextureParameteri(m_depthTextureID, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTextureParameteri(m_depthTextureID, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

            // Outside the map (beyond the cone) the border is read: the farthest depth, so nothing there is in shadow.
            glTextureParameteri(m_depthTextureID, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
            glTextureParameteri(m_depthTextureID, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
            const float border[4] = {1.0f, 1.0f, 1.0f, 1.0f};
            glTextureParameterfv(m_depthTextureID, GL_TEXTURE_BORDER_COLOR, border);

            // Only a depth attachment: no color is drawn (glNamedFramebufferDrawBuffer GL_NONE says so, or the
            // framebuffer would be incomplete without a color attachment).
            glCreateFramebuffers(1, &m_framebufferID);
            glNamedFramebufferTexture(m_framebufferID, GL_DEPTH_ATTACHMENT, m_depthTextureID, 0);
            glNamedFramebufferDrawBuffer(m_framebufferID, GL_NONE);
            glNamedFramebufferReadBuffer(m_framebufferID, GL_NONE);

            constexpr std::string_view framebufferName = "Shadow map";
            constexpr std::string_view textureName = "Shadow map depth";
            glObjectLabel(GL_FRAMEBUFFER, m_framebufferID, static_cast<GLsizei>(framebufferName.size()),
                          framebufferName.data());
            glObjectLabel(GL_TEXTURE, m_depthTextureID, static_cast<GLsizei>(textureName.size()), textureName.data());

            const GLenum status = glCheckNamedFramebufferStatus(m_framebufferID, GL_FRAMEBUFFER);
            if (status != GL_FRAMEBUFFER_COMPLETE)
                Core::Log::Write(Core::LogCategory::Renderer, Core::LogLevel::Error,
                                 "Shadow map framebuffer is incomplete (status 0x{:x})", status);
            m_size = size;
        }

        glBindFramebuffer(GL_FRAMEBUFFER, m_framebufferID);
        glViewport(0, 0, m_size, m_size);
        // The depth is written only while the depth mask allows it, clearing included (the sprites switch it off).
        glDepthMask(GL_TRUE);
        glClear(GL_DEPTH_BUFFER_BIT);
    }

    void ShadowMap::BindTexture(std::uint32_t unit) const
    {
        glBindTextureUnit(unit, m_depthTextureID);
    }

    int ShadowMap::GetSize() const noexcept
    {
        return m_size;
    }
}
