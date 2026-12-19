#include "Renderer/MenuTitleRenderer.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/OpenGL/ShaderInterface.h"

#include <glad/gl.h>
#include <glm/vec4.hpp>

namespace Abomination::Renderer
{
    int MenuTitleRenderer::Draw(glm::vec2 screenSize, float time, float opacity, const GLTexture& title,
                                const GLTexture& masks, const GLShaderProgram& program) const
    {
        PROFILE_ZONE();
        if (opacity <= 0.0f)
            return 0;

        // The place of the picture in pixels (x, y of its top left corner, width, height), scaled from 1080p by the
        // height of the screen.
        const float scale = screenSize.y / 1080.0f;
        const glm::vec2 size = SizeAt1080 * scale;
        const glm::vec4 rect((screenSize.x - size.x) * 0.5f, TopAt1080 * scale, size.x, size.y);

        program.Use();
        program.SetUniform(MenuTitleScreenSizeUniform, screenSize);
        program.SetUniform(MenuTitleRectUniform, rect);
        program.SetUniform(MenuTitleTimeUniform, time);
        program.SetUniform(MenuTitleScaleUniform, scale);
        program.SetUniform(MenuTitleOpacityUniform, opacity);
        title.Bind(MenuTitleTextureUnit);
        masks.Bind(MenuTitleMasksTextureUnit);

        // Premultiplied alpha: the shader covers by its alpha and adds the light of the embers and the fire on top (see
        // the end of MenuTitle.frag). No depth, both sides of the quad.
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        m_emptyVertexArray.Bind();
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glDisable(GL_BLEND);
        return 1;
    }
}
