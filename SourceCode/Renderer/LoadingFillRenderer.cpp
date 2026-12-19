#include "Renderer/LoadingFillRenderer.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/OpenGL/ShaderInterface.h"

#include <glad/gl.h>

namespace Abomination::Renderer
{
    int LoadingFillRenderer::Draw(glm::vec4 rect, glm::vec2 screenSize, float time, float progress, float opacity,
                                  const GLShaderProgram& program) const
    {
        if (progress <= 0.0f || opacity <= 0.0f || rect.z <= 0.0f || rect.w <= 0.0f)
            return 0;
        PROFILE_ZONE();

        program.Use();
        program.SetUniform(LoadingFillScreenSizeUniform, screenSize);
        program.SetUniform(LoadingFillRectUniform, rect);
        program.SetUniform(LoadingFillTimeUniform, time);
        program.SetUniform(LoadingFillProgressUniform, progress);
        program.SetUniform(LoadingFillOpacityUniform, opacity);

        // Straight alpha over the picture of the groove; no depth, both sides of the quad.
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        m_emptyVertexArray.Bind();
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glDisable(GL_BLEND);
        return 1;
    }
}
