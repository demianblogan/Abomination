#include "Renderer/PlanarReflection.h"

#include "Renderer/OpenGL/RenderCommands.h"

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

    void PlanarReflection::Begin(int width, int height, const glm::vec4& clearColor)
    {
        assert(width > 0 && height > 0);
        if (!m_framebuffer.has_value() || m_framebuffer->GetWidth() != width || m_framebuffer->GetHeight() != height)
            m_framebuffer = GLFramebuffer::Create(width, height, "Water reflection");
        m_framebuffer->Bind();
        ClearFrame(clearColor);
    }

    void PlanarReflection::BindColorTexture(std::uint32_t unit) const
    {
        assert(m_framebuffer.has_value());
        m_framebuffer->BindColorTexture(unit);
    }
}
