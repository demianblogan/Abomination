#include "Renderer/MenuFogRenderer.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/OpenGL/ShaderInterface.h"

#include <glad/gl.h>

namespace Abomination::Renderer
{
    int MenuFogRenderer::Draw(std::span<const MenuFogPatch> patches, glm::vec2 screenSize, float time,
                              const GLShaderProgram& program) const
    {
        if (patches.empty())
            return 0;
        PROFILE_ZONE();

        program.Use();
        program.SetUniform(MenuFogScreenSizeUniform, screenSize);
        program.SetUniform(MenuFogTimeUniform, time);
        program.SetUniform(MenuFogScaleUniform, screenSize.y / 1080.0f);

        // Straight alpha over the picture of the game; no depth, both sides of the quad.
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        m_emptyVertexArray.Bind();
        int drawCallCount = 0;
        for (const MenuFogPatch& patch : patches)
        {
            program.SetUniform(MenuFogRectUniform, patch.rect);
            program.SetUniform(MenuFogStrengthUniform, patch.strength);
            program.SetUniform(MenuFogSeedUniform, patch.seed);
            glDrawArrays(GL_TRIANGLES, 0, 6);
            ++drawCallCount;
        }
        glDisable(GL_BLEND);
        return drawCallCount;
    }
}
