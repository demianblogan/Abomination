#pragma once

#include "Renderer/OpenGL/GLShaderProgram.h"
#include "Renderer/OpenGL/GLTexture.h"
#include "Renderer/OpenGL/GLVertexArray.h"

#include <glm/vec2.hpp>

namespace Abomination::Renderer
{
    // Draws the title of the main menu over its scene: the letters of the game's name in tarnished bronze, a gleam passing
    // over them every few seconds, with a dark outline, over a band of dark smoke with embers rising through it and a
    // faint glow of fire behind the letters, all moving (made in the fragment shader, Shaders/MenuTitle, from noise).
    // One quad round the title, blended over what is there.
    class MenuTitleRenderer
    {
    public:
        // The picture of the title (Tools/Blender/MakeMainTitle.py): 2000 x 400 pixels, the letters in the middle.
        static constexpr glm::vec2 PictureSize{2000.0f, 400.0f};

        // Where the picture is on a screen 1080 pixels high: its size, and its top 40 pixels below the top of the screen,
        // in the middle across. Scaled with the height of the screen.
        static constexpr glm::vec2 SizeAt1080{1150.0f, 230.0f};
        static constexpr float TopAt1080 = 40.0f;

        // Draws the title onto the screen bound now, of screenSize pixels. time: seconds the menu has been seen (the
        // smoke drifts, the embers rise and the fire flickers by it). title: the picture of the title; masks: its outline
        // and glow (Tools/Blender/MakeMainTitleGlow.py). opacity: how much of it is seen, 0..1. Returns the number of draw
        // calls (1; 0 when nothing of it is seen).
        int Draw(glm::vec2 screenSize, float time, float opacity, const GLTexture& title, const GLTexture& masks,
                 const GLShaderProgram& program) const;

    private:
        // No vertex buffer: the vertex shader makes the corners of the quad from gl_VertexID.
        GLVertexArray m_emptyVertexArray;
    };
}
