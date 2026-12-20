#pragma once

#include "Renderer/OpenGL/GLFramebuffer.h"
#include "Renderer/OpenGL/GLShaderProgram.h"
#include "Renderer/OpenGL/GLVertexArray.h"

#include <optional>

namespace Abomination::Renderer
{
    // The level behind the pause menu: the frame on the screen when the game was paused, kept, blurred once, and drawn
    // every frame of the pause in place of the scene (which is not drawn at all meanwhile: the pause costs the GPU almost
    // nothing). Over the pause menu's darkening (0..1) the sharp frame gives way to the blurred one, darker, paler, with a
    // vignette, so the items of the menu read over it. One shader (Shaders/PauseBackdrop) does the blur and the drawing.
    // Requires a current OpenGL context. Move-only.
    class PauseBackdrop
    {
    public:
        // Whether a frame is kept, of the size of the screen now (a window resized during the pause needs a new one).
        [[nodiscard]] bool IsCaptured(int screenWidthInPixels, int screenHeightInPixels) const noexcept;

        // Keeps the screen as it is now (the scene just put onto it, before the interface) and blurs it.
        void Capture(int screenWidthInPixels, int screenHeightInPixels, const GLShaderProgram& program);

        // Lets the frame go: the next pause, or the options changed during this one, capture a new one.
        void Forget() noexcept;

        // Draws the kept frame over the whole screen bound now: sharp at darkening 0, blurred and dark at 1. Returns the
        // number of draw calls.
        int Draw(float darkening, const GLShaderProgram& program) const;

    private:
        // The frame as it was, the size of the screen; the blur, a quarter of its size each way (a wide blur is cheap
        // there and as soft as at full size), and a second picture of that size for the passes to go back and forth.
        std::optional<GLFramebuffer> m_frame;
        std::optional<GLFramebuffer> m_blurred;
        std::optional<GLFramebuffer> m_blurScratch;
        bool m_isCaptured = false;

        // No vertex buffer: the vertex shader makes the triangle over the screen from gl_VertexID.
        GLVertexArray m_emptyVertexArray;
    };
}
