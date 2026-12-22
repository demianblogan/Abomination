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
#include <array>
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
        m_hasObjectMotion = false;
        m_isUpscaled = false;
    }

    const GLFramebuffer& SceneFramebuffer::GetPicture() const
    {
        assert(m_framebuffer.has_value());
        return m_isUpscaled ? *m_upscaled : *m_framebuffer;
    }

    void SceneFramebuffer::SwapUpscaledColor(GLTexture& picture)
    {
        assert(m_framebuffer.has_value());
        if (!m_upscaled.has_value() || m_upscaled->GetWidth() != picture.GetWidth() ||
            m_upscaled->GetHeight() != picture.GetHeight())
            m_upscaled = GLFramebuffer::CreateDisplay(picture.GetWidth(), picture.GetHeight(), "Upscaled scene", true);
        std::uint32_t textureID = 0;
        picture.SwapID(textureID);
        m_upscaled->SwapColorTexture(textureID);
        picture.SwapID(textureID);
        m_isUpscaled = true;
    }

    void SceneFramebuffer::BeginObjectMotion()
    {
        assert(m_framebuffer.has_value());
        const int width = m_framebuffer->GetWidth();
        const int height = m_framebuffer->GetHeight();
        if (!m_objectMotion.has_value() || m_objectMotion->GetWidth() != width || m_objectMotion->GetHeight() != height)
        {
            m_objectMotion = GLTexture::CreateMotionImage(width, height);
            m_framebuffer->AttachSecondColorTexture(m_objectMotion->GetID());
        }
        const std::array<float, 2> noMotion{0.0f, 0.0f};
        glClearTexImage(m_objectMotion->GetID(), 0, GL_RG, GL_FLOAT, noMotion.data());
        m_framebuffer->DrawIntoSecondColorOnly(true);
        m_hasObjectMotion = true;
    }

    void SceneFramebuffer::BeginColorAndObjectMotion()
    {
        // Without the prepass nothing has made and cleared the picture of the motion yet.
        if (!m_hasObjectMotion)
            BeginObjectMotion();
        m_framebuffer->DrawIntoBothColors();
    }

    void SceneFramebuffer::EndObjectMotion()
    {
        assert(m_framebuffer.has_value());
        m_framebuffer->DrawIntoSecondColorOnly(false);
    }

    const GLTexture* SceneFramebuffer::GetObjectMotion() const noexcept
    {
        return m_hasObjectMotion && m_objectMotion.has_value() ? &*m_objectMotion : nullptr;
    }

    void SceneFramebuffer::Resume() const
    {
        assert(m_framebuffer.has_value());
        m_framebuffer->Bind();
    }

    void SceneFramebuffer::CopyDepthTo(std::uint32_t framebufferID, int width, int height) const
    {
        assert(m_framebuffer.has_value());
        m_framebuffer->BlitDepthTo(framebufferID, width, height);
    }

    namespace
    {
        // Binds framebuffer, made first (again) when it is missing or of another size: a picture as the screen shows it
        // (see GLFramebuffer::CreateDisplay).
        void BindDisplayFramebuffer(std::optional<GLFramebuffer>& framebuffer, int width, int height, std::string_view name)
        {
            if (!framebuffer.has_value() || framebuffer->GetWidth() != width || framebuffer->GetHeight() != height)
                framebuffer = GLFramebuffer::CreateDisplay(width, height, name);
            framebuffer->Bind();
        }
    }

    void SceneFramebuffer::Present(const PresentShaders& shaders, const RenderSettings& settings,
                                   const EyeAdaptation* eyeAdaptation, const Bloom* bloom, const GLTexture* colorGrade,
                                   float blowAberration, int screenWidthInPixels, int screenHeightInPixels,
                                   float screenBlur) const
    {
        PROFILE_ZONE();
        PROFILE_GPU_ZONE("Present");

        assert(m_framebuffer.has_value());

        // The picture is written at the size of the scene when FSR stretches it over the screen afterwards (see
        // RenderSettings::upscaling), else at the size of the screen (the shader stretches the scene smoothly then).
        // Straight onto the screen when nothing follows: framebuffer 0, the back buffer of the window, every pixel of it
        // written, so not cleared. Else into a framebuffer of its own, for FXAA and FSR to read.
        const int sceneWidth = GetPicture().GetWidth();
        const int sceneHeight = GetPicture().GetHeight();
        const bool isSmaller = sceneWidth < screenWidthInPixels || sceneHeight < screenHeightInPixels;
        const Upscaling upscaling = GetActiveUpscaling(settings);
        const bool usesFsr = upscaling == Upscaling::FSR && isSmaller;
        const bool usesSharpened = upscaling == Upscaling::Sharpened && isSmaller;
        const bool usesSharpen = usesFsr || usesSharpened;
        const bool usesFxaa = settings.antiAliasing == AntiAliasing::FXAA;
        const int pictureWidth = usesSharpen ? sceneWidth : screenWidthInPixels;
        const int pictureHeight = usesSharpen ? sceneHeight : screenHeightInPixels;
        if (usesFxaa || usesSharpen)
            BindDisplayFramebuffer(m_displayFramebuffer, pictureWidth, pictureHeight, "Display");
        else
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        SetViewport(pictureWidth, pictureHeight);
        const GLShaderProgram& program = shaders.present;

        // Every pixel is written as it is: nothing in front to test against, nothing to blend with.
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);

        program.Use();

        // Stops become a multiplier: +1 stop = x2, -1 stop = x0.5 (2 to the power of the stops). A view of one property of
        // the surfaces (a color, a roughness) is shown as it is: no exposure, no tone mapping curve, only sRGB. The light
        // alone is light, as bright as in the game, so it is shown like the game.
        const bool isPropertyShown =
            settings.shadingView != ShadingView::Final && settings.shadingView != ShadingView::LightOnly;
        const float exposure = isPropertyShown ? 1.0f : std::exp2(settings.exposureStops + settings.brightnessStops);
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
        program.SetUniform(PresentBloomStrengthUniform,
                           usesBloom && settings.bloom.isEnabled ? settings.bloom.strength : 0.0f);

        // The screen blurred behind the weapon wheel: a small level of the chain of bloom (1/8 of the scene), a wide
        // blur, divided by the number of blurs summed in it (see Bloom::GetLevelCount).
        constexpr int BlurLevel = 2;
        const bool usesBlur = usesBloom && screenBlur > 0.0f && bloom->GetLevelCount() > BlurLevel;
        program.SetUniform(PresentScreenBlurUniform, usesBlur ? screenBlur : 0.0f);
        program.SetUniform(PresentBlurLevelUniform, static_cast<float>(BlurLevel));
        program.SetUniform(PresentBlurScaleUniform,
                           usesBlur ? 1.0f / static_cast<float>(bloom->GetLevelCount() - BlurLevel) : 0.0f);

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
        // The grain comes with the last pass, after the smoothing and the stretching.
        program.SetUniform(PresentGrainStrengthUniform, usesFxaa || usesSharpen ? 0.0f : grainStrength);
        program.SetUniform(PresentFrameUniform, frame);
        program.SetUniform(PresentIsForFxaaUniform, usesFxaa);
        const float aberration = std::max(blowAberration, film.chromaticAberrationTest);
        program.SetUniform(PresentChromaticAberrationUniform, film.isChromaticAberrationEnabled && !isPropertyShown
                                                                  ? film.chromaticAberrationStrength * aberration
                                                                  : 0.0f);
        const glm::vec2 pictureSize(static_cast<float>(pictureWidth), static_cast<float>(pictureHeight));
        const glm::vec2 screenSize(static_cast<float>(screenWidthInPixels), static_cast<float>(screenHeightInPixels));
        program.SetUniform(PresentInverseScreenSizeUniform, 1.0f / pictureSize);
        // Temporal anti-aliasing (TAA, or FSR 3 with its RCAS left out: this is the same sharpening) softens the picture a
        // little: at the size of the screen Present sharpens it as it reads it (smaller, the sharpening of the stretching
        // does).
        const bool sharpensHere =
            (settings.antiAliasing == AntiAliasing::TAA || settings.isFsr3Enabled) && !usesSharpen && !isSmaller;
        // A stop softer than after FSR: the edges are smooth already, and more would light a rim along them.
        program.SetUniform(PresentSharpnessUniform, sharpensHere ? std::exp2(-settings.fsrSharpnessStops - 1.0f) : 0.0f);

        GetPicture().BindColorTexture(SceneColorTextureUnit);
        m_emptyVertexArray.Bind();
        glDrawArrays(GL_TRIANGLES, 0, 3);

        // FXAA: the picture smoothed, at its own size (before FSR stretches it: the stairs are a pixel of the scene
        // high there). Onto the screen with the grain when FSR does not follow.
        const GLFramebuffer* picture = m_displayFramebuffer.has_value() ? &*m_displayFramebuffer : nullptr;
        if (usesFxaa)
        {
            PROFILE_GPU_ZONE("FXAA");
            if (usesSharpen)
                BindDisplayFramebuffer(m_smoothedFramebuffer, pictureWidth, pictureHeight, "Smoothed");
            else
                glBindFramebuffer(GL_FRAMEBUFFER, 0);
            shaders.fxaa.Use();
            shaders.fxaa.SetUniform(FxaaInverseSizeUniform, 1.0f / pictureSize);
            shaders.fxaa.SetUniform(FxaaGrainStrengthUniform, usesSharpen ? 0.0f : grainStrength);
            shaders.fxaa.SetUniform(FxaaFrameUniform, frame);
            picture->BindColorTexture(FxaaPictureTextureUnit);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            if (usesSharpen)
                picture = &*m_smoothedFramebuffer;
        }

        // FSR: the picture stretched over the screen along its edges (EASU), then sharpened onto the screen with the
        // grain (RCAS). Upscaling::Sharpened leaves EASU out: RCAS stretches the picture itself as it reads it.
        if (usesSharpen)
        {
            PROFILE_GPU_ZONE("FSR");
            if (usesFsr)
            {
                PROFILE_GPU_ZONE("FSR stretch");
                BindDisplayFramebuffer(m_upscaledFramebuffer, screenWidthInPixels, screenHeightInPixels, "Upscaled");
                SetViewport(screenWidthInPixels, screenHeightInPixels);
                shaders.fsrUpscale.Use();
                shaders.fsrUpscale.SetUniform(FsrUpscaleScaleUniform, pictureSize / screenSize);
                picture->BindColorTexture(FsrUpscalePictureTextureUnit);
                glDrawArrays(GL_TRIANGLES, 0, 3);
            }

            {
                PROFILE_GPU_ZONE("FSR sharpen");
                glBindFramebuffer(GL_FRAMEBUFFER, 0);
                SetViewport(screenWidthInPixels, screenHeightInPixels);
                shaders.fsrSharpen.Use();
                // Stops become a factor: 0 stops the sharpest (1), every stop half as sharp.
                shaders.fsrSharpen.SetUniform(FsrSharpenSharpnessUniform, std::exp2(-settings.fsrSharpnessStops));
                shaders.fsrSharpen.SetUniform(FsrSharpenGrainStrengthUniform, grainStrength);
                shaders.fsrSharpen.SetUniform(FsrSharpenFrameUniform, frame);
                shaders.fsrSharpen.SetUniform(FsrSharpenInverseScreenSizeUniform, 1.0f / screenSize);
                if (usesFsr)
                    m_upscaledFramebuffer->BindColorTexture(FsrSharpenPictureTextureUnit);
                else
                    picture->BindColorTexture(FsrSharpenPictureTextureUnit);
                glDrawArrays(GL_TRIANGLES, 0, 3);
            }
        }

        // The other passes expect the depth test on (the game interface switches it off for itself).
        glEnable(GL_DEPTH_TEST);
    }

    void SceneFramebuffer::BindColorTexture(std::uint32_t unit) const
    {
        GetPicture().BindColorTexture(unit);
    }

    void SceneFramebuffer::BindDepthTexture(std::uint32_t unit) const
    {
        assert(m_framebuffer.has_value());
        m_framebuffer->BindDepthTexture(unit);
    }

    void SceneFramebuffer::BindColorAsImage(std::uint32_t unit) const
    {
        GetPicture().BindColorAsImage(unit);
    }

    void SceneFramebuffer::CopyColorFrom(const GLTexture& picture)
    {
        assert(m_framebuffer.has_value() && picture.GetWidth() == m_framebuffer->GetWidth() &&
               picture.GetHeight() == m_framebuffer->GetHeight());
        m_framebuffer->CopyColorFrom(picture.GetID());
    }

    void SceneFramebuffer::SwapColorTexture(GLTexture& picture)
    {
        assert(m_framebuffer.has_value() && picture.GetWidth() == m_framebuffer->GetWidth() &&
               picture.GetHeight() == m_framebuffer->GetHeight());
        std::uint32_t textureID = 0;
        picture.SwapID(textureID);
        m_framebuffer->SwapColorTexture(textureID);
        picture.SwapID(textureID);
    }

    void SceneFramebuffer::CopyColorTo(std::uint32_t colorTextureID) const
    {
        assert(m_framebuffer.has_value());
        m_framebuffer->CopyColorTo(colorTextureID);
    }

    void SceneFramebuffer::CopyTo(std::uint32_t colorTextureID, std::uint32_t depthTextureID) const
    {
        assert(m_framebuffer.has_value());
        m_framebuffer->CopyTo(colorTextureID, depthTextureID);
    }

    void SceneFramebuffer::BlitColorTo(const GLFramebuffer& target) const
    {
        GetPicture().BlitColorTo(target);
    }

    int SceneFramebuffer::GetWidth() const noexcept
    {
        return m_framebuffer.has_value() ? GetPicture().GetWidth() : 0;
    }

    int SceneFramebuffer::GetHeight() const noexcept
    {
        return m_framebuffer.has_value() ? GetPicture().GetHeight() : 0;
    }
}
