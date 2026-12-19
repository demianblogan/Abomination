#pragma once

#include "Renderer/OpenGL/GLShaderProgram.h"
#include "Renderer/OpenGL/GLVertexArray.h"

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <span>

namespace Abomination::Renderer
{
    // A patch of fog behind an item of a menu (UI::MenuFog turned into what the shader needs).
    struct MenuFogPatch
    {
        // The box of the item in pixels of the screen: x and y of its top left corner (from the top left), width, height.
        glm::vec4 rect{0.0f};
        // 0..1: how thick the fog is.
        float strength = 0.0f;
        // Shifts its noise, so two patches do not billow alike.
        float seed = 0.0f;
    };

    // Draws the fog behind the items of a menu under the mouse: a soft, pale, slowly billowing patch round each item,
    // made in the fragment shader (Shaders/MenuFog) from noise. One quad per patch, blended over what is there.
    class MenuFogRenderer
    {
    public:
        // Draws the patches onto the screen bound now, of screenSize pixels. time: seconds, by which the fog billows.
        // Returns the number of draw calls (one per patch).
        int Draw(std::span<const MenuFogPatch> patches, glm::vec2 screenSize, float time,
                 const GLShaderProgram& program) const;

    private:
        // No vertex buffer: the vertex shader makes the corners of the quad from gl_VertexID.
        GLVertexArray m_emptyVertexArray;
    };
}
