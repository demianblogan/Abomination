#pragma once

#include "Renderer/OpenGL/GLFramebuffer.h"
#include "Renderer/OpenGL/GLVertexArray.h"
#include "Renderer/RenderSettings.h"

#include <glm/vec4.hpp>

#include <cstdint>
#include <optional>

namespace Abomination::Renderer
{
    class Bloom;
    class EyeAdaptation;
    class GLShaderProgram;
    class GLTexture;

    // Where the 3D scene is drawn before it reaches the screen: an HDR framebuffer of the size of the window (see
    // GLFramebuffer), holding linear values that may be brighter than 1. A frame:
    //
    //   Begin()    the world, the effects, the debug lines and the weapon are drawn into the framebuffer
    //   Present()  one triangle over the whole screen reads every pixel of it and writes its color onto the screen,
    //              converted into what the screen expects (the Present shader: linear -> sRGB)
    //
    // after which the game interface and the debug overlay are drawn on the screen as before, in sRGB. Requires a current
    // OpenGL context. Move-only.
    class SceneFramebuffer
    {
    public:
        // Draws go into the framebuffer from now on. It is made at the first frame and made again when the size of the
        // window changes (both greater than 0). clearColor: the background, in linear values; the depth is cleared too.
        void Begin(int widthInPixels, int heightInPixels, const glm::vec4& clearColor);

        // Writes the scene onto the screen through program (Present): the glow of bloom mixed in (when it is given and
        // has one), multiplied by the exposure (the stops of settings, plus those of eyeAdaptation when it is given and
        // switched on), fitted into 0..1 by the tone mapping of settings, converted into sRGB, graded by the color table
        // colorGrade (see BuildColorGradeTable; none: as it is), its colors split by blowAberration (0..1, how strong the
        // last blow still is, see FilmSettings). With FXAA in settings the picture goes into a framebuffer of its own
        // first, and fxaaProgram (Fxaa) smooths it onto the screen. Leaves the screen bound for what is drawn over the
        // scene. Only after Begin() in the same frame.
        void Present(const GLShaderProgram& program, const GLShaderProgram& fxaaProgram, const RenderSettings& settings,
                     const EyeAdaptation* eyeAdaptation, const Bloom* bloom, const GLTexture* colorGrade,
                     float blowAberration, int screenWidthInPixels, int screenHeightInPixels) const;

        // The picture of the scene for a shader that reads it (eye adaptation counts its pixels), and its size in pixels.
        // Only after Begin().
        void BindColorTexture(std::uint32_t unit) const;
        [[nodiscard]] int GetWidth() const noexcept;
        [[nodiscard]] int GetHeight() const noexcept;

    private:
        std::optional<GLFramebuffer> m_framebuffer;

        // The finished picture before FXAA, of the size of the screen; made by the first Present with FXAA and again when
        // the screen changes its size.
        mutable std::optional<GLFramebuffer> m_displayFramebuffer;

        // The Present triangle needs no vertex data (its corners come from gl_VertexID), but OpenGL Core draws nothing
        // without a vertex array bound, so an empty one is kept for it.
        GLVertexArray m_emptyVertexArray;

        // How many frames were presented: the grain of film is new every frame. Counted by Present, which changes nothing
        // else of the framebuffer.
        mutable std::uint32_t m_frameIndex = 0;
    };
}
