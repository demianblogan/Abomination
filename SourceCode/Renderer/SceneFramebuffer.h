#pragma once

#include "Renderer/OpenGL/GLFramebuffer.h"
#include "Renderer/OpenGL/GLTexture.h"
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
        // The shaders of Present: Present itself, FXAA (Fxaa), and the two passes of FSR (FsrUpscale, FsrSharpen).
        struct PresentShaders
        {
            const GLShaderProgram& present;
            const GLShaderProgram& fxaa;
            const GLShaderProgram& fsrUpscale;
            const GLShaderProgram& fsrSharpen;
        };

        // Draws go into the framebuffer from now on. It is made at the first frame and made again when the size of the
        // window changes (both greater than 0). clearColor: the background, in linear values; the depth is cleared too.
        void Begin(int widthInPixels, int heightInPixels, const glm::vec4& clearColor);

        // Draws go into the framebuffer again, as Begin left it (nothing cleared), after passes that drew into framebuffers
        // of their own in between. Only after Begin() in the same frame.
        void Resume() const;

        // Copies the depth of the scene, shrunk to width x height (every pixel takes the depth of the nearest pixel of the
        // scene, no blending of depths), into the depth of the framebuffer framebufferID (DEPTH_COMPONENT32F, as the scene's).
        // Only after Begin().
        void CopyDepthTo(std::uint32_t framebufferID, int width, int height) const;

        // Writes the scene onto the screen through program (Present): the glow of bloom mixed in (when it is given and
        // has one), multiplied by the exposure (the stops of settings, plus those of eyeAdaptation when it is given and
        // switched on), fitted into 0..1 by the tone mapping of settings, converted into sRGB, graded by the color table
        // colorGrade (see BuildColorGradeTable; none: as it is), its colors split by blowAberration (0..1, how strong the
        // last blow still is, see FilmSettings), blurred by screenBlur (0..1, behind the weapon wheel; read from the chain of
        // bloom, which must then have been updated). Then, as settings say, FXAA smooths it (shaders.fxaa) and FSR stretches
        // the smaller scene over the screen (shaders.fsrUpscale, then shaders.fsrSharpen), each pass into a framebuffer of
        // its own and the last onto the screen. Leaves the screen bound for what is drawn over the scene. Only after
        // Begin() in the same frame.
        void Present(const PresentShaders& shaders, const RenderSettings& settings, const EyeAdaptation* eyeAdaptation,
                     const Bloom* bloom, const GLTexture* colorGrade, float blowAberration, int screenWidthInPixels,
                     int screenHeightInPixels, float screenBlur = 0.0f) const;

        // The picture of the scene for a shader that reads it (eye adaptation counts its pixels), and its size in pixels.
        // Only after Begin().
        void BindColorTexture(std::uint32_t unit) const;

        // The depth of the scene for a shader that reads it (the motion blur), and a picture of the size of the scene
        // (four half floats) that replaces its colors (the blurred scene). Only after Begin().
        void BindDepthTexture(std::uint32_t unit) const;
        void CopyColorFrom(const GLTexture& picture);

        // Exchanges the colors of the scene with picture, of the size of the scene and four half floats
        // (GLTexture::CreateColorImage): picture becomes the scene, and the scene picture. Faster than CopyColorFrom when
        // the old scene is still needed (the frames before of temporal anti-aliasing). Only once the scene is made (by its
        // first Begin).
        void SwapColorTexture(GLTexture& picture);

        // The same with the picture the scene was stretched into by FSR 3 (of the size of the screen, four half floats):
        // from now until the next Begin, the passes that read the picture of the scene (BindColorTexture, Present, the
        // sizes) read that one, of its size; the depth stays that of the scene as it was drawn.
        void SwapUpscaledColor(GLTexture& picture);

        // The picture of the scene for a compute shader that adds to it in place (see SunShafts). Only after Begin().
        void BindColorAsImage(std::uint32_t unit) const;

        // Copies the colors and the depths of the scene into two textures of its size, RGBA16F and DEPTH_COMPONENT32F (see
        // WaterRenderer).
        void CopyTo(std::uint32_t colorTextureID, std::uint32_t depthTextureID) const;
        // The colors alone, into a texture of the size of the scene and the same format (see Fsr3::CaptureOpaque).
        void CopyColorTo(std::uint32_t colorTextureID) const;

        // Writes the colors of the scene over the whole of target, shrunk to its size (see ScreenReflections).
        void BlitColorTo(const GLFramebuffer& target) const;
        [[nodiscard]] int GetWidth() const noexcept;
        [[nodiscard]] int GetHeight() const noexcept;

        // Around the depth prepass: the draws write the second output of their shader (how far a pixel moved with its
        // object, see ObjectMotion) into a picture of its own (rg16f, cleared to no motion), and nothing into the colors.
        void BeginObjectMotion();
        void EndObjectMotion();
        // The same for draws after the prepass, which write their colors too (the leaves in the wind): added to the motion
        // the prepass wrote in this frame, or to none. Ended by EndObjectMotion as well.
        void BeginColorAndObjectMotion();
        // That picture, once the prepass wrote it in this frame (since Begin); none otherwise.
        [[nodiscard]] const GLTexture* GetObjectMotion() const noexcept;

    private:
        std::optional<GLFramebuffer> m_framebuffer;

        // The picture stretched by FSR 3 (see SwapUpscaledColor), and whether it is the picture of this frame.
        std::optional<GLFramebuffer> m_upscaled;
        bool m_isUpscaled = false;
        [[nodiscard]] const GLFramebuffer& GetPicture() const;

        std::optional<GLTexture> m_objectMotion;
        bool m_hasObjectMotion = false;

        // The finished picture before FXAA and FSR (of the size of the scene with FSR, else of the screen), the picture
        // after FXAA when FSR follows, and the picture stretched by FSR before it is sharpened. Each made by the first
        // Present that needs it and again when its size changes.
        mutable std::optional<GLFramebuffer> m_displayFramebuffer;
        mutable std::optional<GLFramebuffer> m_smoothedFramebuffer;
        mutable std::optional<GLFramebuffer> m_upscaledFramebuffer;

        // The Present triangle needs no vertex data (its corners come from gl_VertexID), but OpenGL Core draws nothing
        // without a vertex array bound, so an empty one is kept for it.
        GLVertexArray m_emptyVertexArray;

        // How many frames were presented: the grain of film is new every frame. Counted by Present, which changes nothing
        // else of the framebuffer.
        mutable std::uint32_t m_frameIndex = 0;
    };
}
