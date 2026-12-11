#include "Renderer/SceneFramebuffer.h"

#include "Core/Profiling/ProfileZone.h"
#include "Renderer/Bloom.h"
#include "Renderer/EyeAdaptation.h"
#include "Renderer/OpenGL/GLShaderProgram.h"
#include "Renderer/OpenGL/GLTexture.h"
#include "Renderer/OpenGL/GPUProfileZone.h"
#include "Renderer/OpenGL/RenderCommands.h"
#include "Renderer/OpenGL/ShaderInterface.h"

#include <glad/gl.h>
#include <glm/vec2.hpp>

#include <algorithm>
#include <cassert>
#include <cmath>

namespace Abomination::Renderer
{
    void SceneFramebuffer::Begin(int widthInPixels, int heightInPixels, const glm::vec4& clearColor)
    {
        assert(widthInPixels > 0 && heightInPixels > 0);

        // A framebuffer has a fixed size: a resized window needs a new one (the old one is deleted by the assignment).
        const bool isSizeChanged = m_framebuffer.has_value() && (m_framebuffer->GetWidth() != widthInPixels ||
                                                                  m_framebuffer->GetHeight() != heightInPixels);
        if (!m_framebuffer.has_value() || isSizeChanged)
            m_framebuffer = GLFramebuffer::Create(widthInPixels, heightInPixels, "Scene");

        m_framebuffer->Bind();
        ClearFrame(clearColor);
    }

    void SceneFramebuffer::Present(const GLShaderProgram& program, const GLShaderProgram& fxaaProgram,
                                   const RenderSettings& settings, const EyeAdaptation* eyeAdaptation, const Bloom* bloom,
                                   const GLTexture* colorGrade, float blowAberration, int screenWidthInPixels,
                                   int screenHeightInPixels) const
    {
        PROFILE_ZONE();
        PROFILE_GPU_ZONE("Present");

        assert(m_framebuffer.has_value());

        // Framebuffer 0 is the screen (the back buffer of the window). Every pixel of it is written, so it is not cleared.
        // With FXAA the picture goes into a framebuffer of the size of the screen first.
        const bool usesFxaa = settings.antiAliasing == AntiAliasing::FXAA;
        if (usesFxaa)
        {
            if (!m_displayFramebuffer.has_value() || m_displayFramebuffer->GetWidth() != screenWidthInPixels ||
                m_displayFramebuffer->GetHeight() != screenHeightInPixels)
                m_displayFramebuffer = GLFramebuffer::CreateDisplay(screenWidthInPixels, screenHeightInPixels, "Display");
            m_displayFramebuffer->Bind();
        }
        else
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        // The whole screen, whatever the size of the scene (see RenderSettings::renderScale): the shader stretches it.
        SetViewport(screenWidthInPixels, screenHeightInPixels);

        // Every pixel is written as it is: nothing in front to test against, nothing to blend with.
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);

        program.Use();

        // Stops become a multiplier: +1 stop = x2, -1 stop = x0.5 (2 to the power of the stops). A view of one property of
        // the surfaces (a color, a roughness) is shown as it is: no exposure, no tone mapping curve, only sRGB. The light
        // alone is light, as bright as in the game, so it is shown like the game.
        const bool isPropertyShown =
            settings.shadingView != ShadingView::Final && settings.shadingView != ShadingView::LightOnly;
        const float exposure = isPropertyShown ? 1.0f : std::exp2(settings.exposureStops);
        const ToneMapping toneMapping = isPropertyShown ? ToneMapping::None : settings.toneMapping;
        program.SetUniform(PresentExposureUniform, exposure);
        program.SetUniform(PresentToneMappingUniform, static_cast<int>(toneMapping));

        // The eye adapts to the light, not to a property of the surfaces: the debug views of properties stay as they are.
        const bool usesEyeAdaptation = eyeAdaptation != nullptr && settings.eyeAdaptation.isEnabled && !isPropertyShown;
        if (usesEyeAdaptation)
            eyeAdaptation->BindState();
        program.SetUniform(PresentUsesEyeAdaptationUniform, usesEyeAdaptation);

        // The glow belongs to light as well: none over the views of properties.
        const bool usesBloom = bloom != nullptr && bloom->HasGlow() && !isPropertyShown;
        if (usesBloom)
            bloom->BindGlow(PresentBloomTextureUnit);
        program.SetUniform(PresentBloomStrengthUniform, usesBloom ? settings.bloom.strength : 0.0f);

        // The grade is of the picture, not of a property of the surfaces.
        const bool usesColorGrade = colorGrade != nullptr && !isPropertyShown;
        if (usesColorGrade)
            colorGrade->Bind(PresentColorGradeTextureUnit);
        program.SetUniform(PresentHasColorGradeUniform, usesColorGrade);

        // The film over the picture, not over a property of the surfaces.
        const FilmSettings& film = settings.film;
        program.SetUniform(PresentVignetteStrengthUniform,
                           film.isVignetteEnabled && !isPropertyShown ? film.vignetteStrength : 0.0f);
        const float grainStrength = film.isGrainEnabled && !isPropertyShown ? film.grainStrength : 0.0f;
        const int frame = static_cast<int>(m_frameIndex++ % 1000000u);
        program.SetUniform(PresentGrainStrengthUniform, usesFxaa ? 0.0f : grainStrength);
        program.SetUniform(PresentFrameUniform, frame);
        program.SetUniform(PresentIsForFxaaUniform, usesFxaa);
        const float aberration = std::max(blowAberration, film.chromaticAberrationTest);
        program.SetUniform(PresentChromaticAberrationUniform, film.isChromaticAberrationEnabled && !isPropertyShown
                                                                  ? film.chromaticAberrationStrength * aberration
                                                                  : 0.0f);
        program.SetUniform(PresentInverseScreenSizeUniform,
                           1.0f / glm::vec2(static_cast<float>(screenWidthInPixels), static_cast<float>(screenHeightInPixels)));

        m_framebuffer->BindColorTexture(SceneColorTextureUnit);
        m_emptyVertexArray.Bind();
        glDrawArrays(GL_TRIANGLES, 0, 3);

        // FXAA: the picture smoothed onto the screen, with the grain.
        if (usesFxaa)
        {
            PROFILE_GPU_ZONE("FXAA");
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            SetViewport(screenWidthInPixels, screenHeightInPixels);
            fxaaProgram.Use();
            fxaaProgram.SetUniform(FxaaInverseSizeUniform, 1.0f / glm::vec2(static_cast<float>(screenWidthInPixels),
                                                                            static_cast<float>(screenHeightInPixels)));
            fxaaProgram.SetUniform(FxaaGrainStrengthUniform, grainStrength);
            fxaaProgram.SetUniform(FxaaFrameUniform, frame);
            m_displayFramebuffer->BindColorTexture(FxaaPictureTextureUnit);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }

        // The other passes expect the depth test on (the game interface switches it off for itself).
        glEnable(GL_DEPTH_TEST);
    }

    void SceneFramebuffer::BindColorTexture(std::uint32_t unit) const
    {
        assert(m_framebuffer.has_value());
        m_framebuffer->BindColorTexture(unit);
    }

    int SceneFramebuffer::GetWidth() const noexcept
    {
        return m_framebuffer.has_value() ? m_framebuffer->GetWidth() : 0;
    }

    int SceneFramebuffer::GetHeight() const noexcept
    {
        return m_framebuffer.has_value() ? m_framebuffer->GetHeight() : 0;
    }
}
