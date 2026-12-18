#include "Renderer/WeaponWheelRenderer.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/OpenGL/ShaderInterface.h"

#include <glad/gl.h>

#include <span>

namespace Abomination::Renderer
{
    int WeaponWheelRenderer::Draw(const WeaponWheelPicture& picture, glm::vec2 screenSize,
                                  const GLShaderProgram& program) const
    {
        if (picture.openness <= 0.0f)
            return 0;
        PROFILE_ZONE();

        // Per segment, one vec4: what it shows, how far it is lifted, how far it has appeared.
        std::array<glm::vec4, WeaponWheelPicture::SegmentCount> segments{};
        for (std::size_t index = 0; index < segments.size(); ++index)
            segments[index] = {static_cast<float>(picture.looks[index]), picture.lifts[index], picture.reveals[index], 0.0f};

        program.Use();
        program.SetUniform(WeaponWheelScreenSizeUniform, screenSize);
        program.SetUniform(WeaponWheelCenterUniform, picture.center);
        program.SetUniform(WeaponWheelRadiiUniform, glm::vec2(picture.outerRadius, picture.innerRadius));
        program.SetUniform(WeaponWheelPixelSizeUniform, picture.pixelSize);
        program.SetUniform(WeaponWheelOpennessUniform, picture.openness);
        program.SetUniform(WeaponWheelHeldSegmentUniform, picture.heldSegment);
        program.SetUniform(WeaponWheelPointerUniform,
                           glm::vec2(picture.pointerAngle, picture.isPointerShown ? 1.0f : 0.0f));
        program.SetUniform(WeaponWheelSegmentsUniform, std::span<const glm::vec4>(segments));

        // Straight alpha over the picture of the game; no depth, both sides of the quad.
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
