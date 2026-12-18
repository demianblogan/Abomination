#pragma once

#include "Renderer/OpenGL/GLShaderProgram.h"
#include "Renderer/OpenGL/GLVertexArray.h"

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace Abomination::Renderer
{
    // Draws the fill of the groove on the loading screen: dark blood running along the slot up to how far the level has
    // loaded, made in the fragment shader (Shaders/LoadingFill) from noise. One quad over the slot, blended over the
    // picture of the groove.
    class LoadingFillRenderer
    {
    public:
        // Draws onto the screen bound now, of screenSize pixels. rect: the slot in pixels (x and y of its top left
        // corner, width, height, see UI::LoadingScreen::GetFillRect); time: seconds, by which the blood moves; progress:
        // 0..1, how much of the slot is filled; opacity: 0..1 (it fades with the screen). Returns the number of draw calls.
        int Draw(glm::vec4 rect, glm::vec2 screenSize, float time, float progress, float opacity,
                 const GLShaderProgram& program) const;

    private:
        // No vertex buffer: the vertex shader makes the corners of the quad from gl_VertexID.
        GLVertexArray m_emptyVertexArray;
    };
}
