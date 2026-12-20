#include "Renderer/PauseBackdrop.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/OpenGL/GPUProfileZone.h"
#include "Renderer/OpenGL/RenderCommands.h"
#include "Renderer/OpenGL/ShaderInterface.h"

#include <glad/gl.h>

#include <algorithm>

namespace Abomination::Renderer
{
    namespace
    {
        // The blur goes over the quarter picture this many times, across then down each time: one pass of 9 taps reaches
        // 8 of its pixels either way, two reach further and round the blur off into a smooth bell (no box edges).
        constexpr int BlurRounds = 2;

        // What the shader does (PauseBackdropModeUniform).
        constexpr int BlurMode = 0;
        constexpr int DrawMode = 1;
    }

    bool PauseBackdrop::IsCaptured(int screenWidthInPixels, int screenHeightInPixels) const noexcept
    {
        return m_isCaptured && m_frame.has_value() && m_frame->GetWidth() == screenWidthInPixels &&
               m_frame->GetHeight() == screenHeightInPixels;
    }

    void PauseBackdrop::Capture(int screenWidthInPixels, int screenHeightInPixels, const GLShaderProgram& program)
    {
        PROFILE_ZONE();
        PROFILE_GPU_ZONE("Pause backdrop capture");

        // The pictures are made at the first pause and again when the size of the screen changes.
        const int blurWidth = std::max(1, screenWidthInPixels / 4);
        const int blurHeight = std::max(1, screenHeightInPixels / 4);
        if (!m_frame.has_value() || m_frame->GetWidth() != screenWidthInPixels ||
            m_frame->GetHeight() != screenHeightInPixels)
        {
            m_frame = GLFramebuffer::CreateDisplay(screenWidthInPixels, screenHeightInPixels, "Pause frame");
            m_blurred = GLFramebuffer::CreateDisplay(blurWidth, blurHeight, "Pause blur");
            m_blurScratch = GLFramebuffer::CreateDisplay(blurWidth, blurHeight, "Pause blur scratch");
        }

        // The screen (framebuffer 0, its back buffer: what this frame has drawn so far) copied as it is, then shrunk into
        // the quarter picture, blended smoothly (a blit).
        m_frame->CopyColorFromScreen();
        m_frame->BlitColorTo(*m_blurred);

        // The blur: across into the scratch picture, then down back into the blurred one, BlurRounds times.
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        program.Use();
        program.SetUniform(PauseBackdropModeUniform, BlurMode);
        program.SetUniform(PauseBackdropInverseSizeUniform,
                           glm::vec2(1.0f / static_cast<float>(blurWidth), 1.0f / static_cast<float>(blurHeight)));
        m_emptyVertexArray.Bind();
        for (int round = 0; round < BlurRounds; ++round)
        {
            m_blurScratch->Bind();
            program.SetUniform(PauseBackdropDirectionUniform, glm::vec2(1.0f, 0.0f));
            m_blurred->BindColorTexture(PauseBackdropBlurredTextureUnit);
            glDrawArrays(GL_TRIANGLES, 0, 3);

            m_blurred->Bind();
            program.SetUniform(PauseBackdropDirectionUniform, glm::vec2(0.0f, 1.0f));
            m_blurScratch->BindColorTexture(PauseBackdropBlurredTextureUnit);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }

        // Back to the screen, for what is drawn over the scene.
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        SetViewport(screenWidthInPixels, screenHeightInPixels);
        m_isCaptured = true;
    }

    void PauseBackdrop::Forget() noexcept
    {
        m_isCaptured = false;
    }

    int PauseBackdrop::Draw(float darkening, const GLShaderProgram& program) const
    {
        if (!m_isCaptured)
            return 0;
        PROFILE_ZONE();
        PROFILE_GPU_ZONE("Pause backdrop");

        // Every pixel of the screen written: nothing to test against or blend with.
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        program.Use();
        program.SetUniform(PauseBackdropModeUniform, DrawMode);
        program.SetUniform(PauseBackdropInverseSizeUniform,
                           glm::vec2(1.0f / static_cast<float>(m_frame->GetWidth()),
                                     1.0f / static_cast<float>(m_frame->GetHeight())));
        program.SetUniform(PauseBackdropDarkeningUniform, std::clamp(darkening, 0.0f, 1.0f));
        m_frame->BindColorTexture(PauseBackdropFrameTextureUnit);
        m_blurred->BindColorTexture(PauseBackdropBlurredTextureUnit);
        m_emptyVertexArray.Bind();
        glDrawArrays(GL_TRIANGLES, 0, 3);
        return 1;
    }
}
