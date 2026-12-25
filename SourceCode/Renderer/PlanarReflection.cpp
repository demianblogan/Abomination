#include "Renderer/PlanarReflection.h"

#include "Renderer/OpenGL/RenderCommands.h"

#include <glm/geometric.hpp>

#include <cassert>

namespace Abomination::Renderer
{
    glm::mat4 CalculateMirrorMatrix(float height)
    {
        // y -> -y + 2 * height; x and z stay. (glm matrices are indexed [column][row].)
        glm::mat4 mirror(1.0f);
        mirror[1][1] = -1.0f;
        mirror[3][1] = 2.0f * height;
        return mirror;
    }

    View MirrorView(const View& view, float height)
    {
        return View{
            .viewMatrix = view.viewMatrix * CalculateMirrorMatrix(height),
            .projectionMatrix = view.projectionMatrix,
            .position = glm::vec3(view.position.x, 2.0f * height - view.position.y, view.position.z),
        };
    }

    glm::mat4 CalculateMirrorMatrix(const glm::vec3& point, const glm::vec3& normal)
    {
        // A point p at the distance d = dot(p - point, normal) from the plane goes to p - 2 d normal: every axis loses twice
        // its part along the normal, and the whole is moved by 2 dot(point, normal) normal.
        glm::mat4 mirror(1.0f);
        for (int axis = 0; axis < 3; ++axis)
            mirror[axis] -= glm::vec4(2.0f * normal[axis] * normal, 0.0f);
        mirror[3] = glm::vec4(2.0f * glm::dot(point, normal) * normal, 1.0f);
        return mirror;
    }

    View MirrorView(const View& view, const glm::vec3& point, const glm::vec3& normal)
    {
        const glm::mat4 mirror = CalculateMirrorMatrix(point, normal);
        return View{
            .viewMatrix = view.viewMatrix * mirror,
            .projectionMatrix = view.projectionMatrix,
            .position = glm::vec3(mirror * glm::vec4(view.position, 1.0f)),
        };
    }

    void PlanarReflection::Begin(int width, int height, const glm::vec4& clearColor)
    {
        assert(width > 0 && height > 0);
        if (!m_framebuffer.has_value() || m_framebuffer->GetWidth() != width || m_framebuffer->GetHeight() != height)
            m_framebuffer = GLFramebuffer::Create(width, height, "Planar reflection");
        m_framebuffer->Bind();
        ClearFrame(clearColor);
    }

    void PlanarReflection::BindColorTexture(std::uint32_t unit) const
    {
        assert(m_framebuffer.has_value());
        m_framebuffer->BindColorTexture(unit);
    }
}
