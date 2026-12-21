#pragma once

#include "Renderer/OpenGL/GLBuffer.h"
#include "Renderer/OpenGL/GLShaderProgram.h"
#include "Renderer/OpenGL/GLTexture.h"
#include "Renderer/OpenGL/GPUFrameTimer.h"

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Abomination::Renderer
{
    class SceneFramebuffer;

    // AMD FidelityFX Super Resolution 3.1.6 (FSR 3), the upscaler: a temporal anti-aliasing that can also draw the picture
    // larger than the scene was rendered (Fsr3*.comp, the headers in Assets/Shaders/FidelityFX). Like TAA (see
    // TemporalAntiAliasing) the camera is jittered every frame and the frames are blended over time along the motion of
    // every pixel; but each frame is placed into a picture at the size of the screen (upsampled with a Lanczos filter), and
    // the history is kept or thrown away per pixel from much more than a box of colours: where something was hidden in the
    // frame before (disocclusion), where the shading changed, where the luma flickers, thin bright details it keeps (locks).
    //
    // This is the CPU side of ffx_fsr3upscaler.cpp of the FidelityFX SDK, written again for OpenGL: its textures, its
    // constants and its nine passes in the same order (see Dispatch). Requires a current OpenGL context. Move-only.
    class Fsr3
    {
    public:
        // What a frame gives FSR besides the pictures.
        struct Frame
        {
            // The size the scene was rendered at, and the size of the picture FSR writes (the screen).
            int renderWidth = 0;
            int renderHeight = 0;
            int displayWidth = 0;
            int displayHeight = 0;
            // The jitter of the camera in this frame in pixels of the scene (-0.5..0.5 each way, see CalculateJitter), in
            // the direction the picture was shifted.
            glm::vec2 jitter{0.0f};
            // The camera: its planes (for the depth in metres) and its field of view from top to bottom, in radians.
            float nearPlane = 0.1f;
            float farPlane = 100.0f;
            float verticalFOV = 1.0f;
            // Seconds since the frame before (FSR keeps it within 0..1).
            float deltaTime = 0.0f;
            // The robust contrast adaptive sharpening (RCAS) after the upscaling, and how strong: 0..1.
            bool isSharpened = false;
            float sharpness = 0.0f;
        };

        // How many jitters go round before they repeat at this pair of sizes: 8 at the same size, more when one pixel of
        // the scene covers more pixels of the screen, so every pixel of the screen gets a sample now and then
        // (ffxFsr3UpscalerGetJitterPhaseCount). Needs no OpenGL, tested.
        [[nodiscard]] static int CalculateJitterPhaseCount(int renderWidth, int displayWidth) noexcept;

        // The jitter of a frame in pixels: the Halton sequence of bases 2 and 3 over phaseCount phases, as TAA's (see
        // TemporalAntiAliasing::CalculateJitter) when there are 8. Needs no OpenGL, tested.
        [[nodiscard]] static glm::vec2 CalculateJitter(std::uint32_t frameIndex, int phaseCount) noexcept;

        // How many mipmap levels finer the textures of a scene drawn at renderWidth for displayWidth are read (AMD: the
        // log2 of their ratio, one more level finer): -1 at the full size, -2 at half. Needs no OpenGL, tested.
        [[nodiscard]] static float CalculateMipBias(int renderWidth, int displayWidth) noexcept;

        // The four numbers the shaders turn a depth of the depth buffer into a position in view space with (x, y: the depth
        // as distance = y / (depth - x); z, w: from -1..1 of the screen to view space at the distance 1). The depth of
        // OpenGL (glm::perspective, then 0..1 of the depth range) is the same function of the distance as the depth of
        // Direct3D, so AMD's formulas stand. Needs no OpenGL, tested.
        [[nodiscard]] static glm::vec4 CalculateDeviceToViewDepth(float nearPlane, float farPlane, float verticalFOV,
                                                                  float aspectRatio) noexcept;

        // Compiles the passes from the folder of shaders (Assets/Shaders). On failure the compiler log.
        [[nodiscard]] static std::expected<Fsr3, std::string> Create(const std::filesystem::path& shadersDirectory);

        // Upscales the scene (its colour at the render size) with its depth (r32f, of the world with the weapon in it, see
        // TemporalAntiAliasing::GetDepth) and motion (where every pixel was a frame ago minus where it is, in 0..1 of the
        // picture, without the jitter: rg16f at the render size) into a picture at the
        // display size, and swaps that into the scene (SceneFramebuffer::SwapUpscaledColor). With the reactive mask of
        // this frame (GenerateReactiveMask), if there is one. Forgets the frames before when a size changed or after
        // Reset().
        void Dispatch(SceneFramebuffer& scene, const GLTexture& depth, const GLTexture& motion, const Frame& frame);

        // The reactive mask, as AMD makes it (see Fsr3GenerateReactive.comp): CaptureOpaque keeps a copy of the scene before
        // its transparent things are drawn (after the opaque surfaces and the sky), GenerateReactiveMask, after them, marks
        // where they changed its color. Both before Dispatch, in the same frame.
        void CaptureOpaque(const SceneFramebuffer& scene);
        void GenerateReactiveMask(const SceneFramebuffer& scene);

        // Forgets the frames before: the next Dispatch starts again from its own frame (a new level, the menu, a jump).
        void Reset() noexcept;

        // The GPU time of every pass, for the render sweep (Application/RenderSweep.h): with timing on, every Dispatch
        // measures its passes with timestamp queries (a few microseconds each), and TakePassTimes gives what the GPU has
        // finished since it was last called (a frame or two late), the passes in their order. Off by default.
        struct PassTime
        {
            std::string_view name;
            float milliseconds = 0.0f;
        };
        void SetPassTiming(bool isEnabled) noexcept { m_isPassTimingEnabled = isEnabled; }
        [[nodiscard]] std::vector<PassTime> TakePassTimes() { return std::exchange(m_passTimes, {}); }

    private:
        // A texture FSR works with, of one of the formats of FSR, deleted with the object. GLTexture has no such formats.
        class Texture
        {
        public:
            Texture() = default;
            Texture(std::uint32_t internalFormat, int width, int height, int levelCount = 1);
            Texture(const Texture&) = delete;
            Texture& operator=(const Texture&) = delete;
            Texture(Texture&& other) noexcept;
            Texture& operator=(Texture&& other) noexcept;
            ~Texture();

            [[nodiscard]] std::uint32_t GetID() const noexcept { return m_textureID; }
            [[nodiscard]] std::uint32_t GetFormat() const noexcept { return m_internalFormat; }
            [[nodiscard]] int GetLevelCount() const noexcept { return m_levelCount; }

        private:
            std::uint32_t m_textureID = 0;
            std::uint32_t m_internalFormat = 0;
            int m_levelCount = 0;
        };

        // Everything at the sizes of one pair (render, display): made again when a size changes. The names are AMD's
        // (getInternalResourceDescriptions); the pairs (1, 2) swap every frame: one is last frame's, read, the other this
        // frame's, written.
        struct Resources
        {
            int renderWidth = 0;
            int renderHeight = 0;
            int displayWidth = 0;
            int displayHeight = 0;

            std::array<Texture, 2> accumulation;         // r8, render size: how much history every pixel has
            std::array<Texture, 2> luma;                 // r16f, render size: the luma of this and the last frame
            Texture intermediate;                        // r16f, render size: the farthest depth, then the luma instability
            Texture shadingChange;                       // r8, half render size
            Texture newLocks;                            // r8, display size
            std::array<Texture, 2> internalUpscaled;     // rgba16f, display size: the history (colour and lock)
            Texture spdMips;                             // rg16f, half render size, every level: the pyramids
            Texture farthestDepthMip1;                   // r16f, half render size
            std::array<Texture, 2> lumaHistory;          // rgba8, render size
            Texture dilatedReactiveMasks;                // rgba8, render size
            Texture dilatedDepth;                        // r32f, render size
            Texture dilatedMotionVectors;                // rg16f, render size
            Texture reconstructedPreviousNearestDepth;   // r32ui, render size
            std::optional<GLTexture> output;             // rgba16f, display size: the result, swapped into the scene
        };

        struct Programs
        {
            GLShaderProgram prepareInputs;
            GLShaderProgram lumaPyramid;
            GLShaderProgram shadingChangePyramid;
            GLShaderProgram shadingChange;
            GLShaderProgram prepareReactivity;
            GLShaderProgram lumaInstability;
            GLShaderProgram accumulate;
            GLShaderProgram accumulateSharpened;
            GLShaderProgram rcas;
            GLShaderProgram generateReactive;
        };

        // Linear filtering between texels and levels, clamped at the edges: AMD's s_LinearClamp. Deleted with the object.
        class Sampler
        {
        public:
            Sampler();
            Sampler(const Sampler&) = delete;
            Sampler& operator=(const Sampler&) = delete;
            Sampler(Sampler&& other) noexcept;
            Sampler& operator=(Sampler&& other) noexcept;
            ~Sampler();

            [[nodiscard]] std::uint32_t GetID() const noexcept { return m_samplerID; }

        private:
            std::uint32_t m_samplerID = 0;
        };

        Fsr3(Programs programs, Texture lanczosTable, Texture defaultReactivity, Texture defaultExposure, Sampler sampler,
             GLBuffer constants, GLBuffer spdConstants, GLBuffer rcasConstants, GLBuffer frameInfo, GLBuffer spdCounter);

        // Clears the resources that hold the past: the first frame, or after a reset.
        void ClearHistory(const Resources& resources, int readIndex);

        Programs m_programs;
        // The Lanczos 2 weights over 0..2 (r16 snorm, 128 x 1), a reactivity of 0 and an exposure of 0 (1 x 1 each, the
        // reactive mask and the exposure the game does not give yet).
        Texture m_lanczosTable;
        Texture m_defaultReactivity;
        Texture m_defaultExposure;
        // Bound to every unit FSR samples from.
        Sampler m_sampler;

        // Uniform buffers of the constants (cbFSR3Upscaler, cbSPD, cbRCAS) and the storage buffers of the frame info (the
        // exposure FSR measures) and of the counter of the single pass downsampler.
        GLBuffer m_constants;
        GLBuffer m_spdConstants;
        GLBuffer m_rcasConstants;
        GLBuffer m_frameInfo;
        GLBuffer m_spdCounter;

        std::optional<Resources> m_resources;

        // The copy of the opaque scene (rgba16f) and the reactive mask (r8), at the render size, and whether the mask was
        // made in this frame (until Dispatch).
        std::optional<Texture> m_opaque;
        std::optional<Texture> m_reactive;
        bool m_hasReactiveMask = false;
        int m_opaqueWidth = 0;
        int m_opaqueHeight = 0;

        // What the constants of the last frame were (the previous jitter, sizes) and how many frames were blended since
        // the history was forgotten.
        glm::vec2 m_previousJitter{0.0f};
        int m_previousRenderWidth = 0;
        int m_previousRenderHeight = 0;
        int m_previousDisplayWidth = 0;
        int m_previousDisplayHeight = 0;
        float m_jitterPhaseCount = 0.0f;
        float m_frameIndex = 0.0f;
        // Which of each pair is read this frame: swaps every frame.
        std::uint32_t m_resourceFrameIndex = 0;
        bool m_isReset = true;

        // The timers of the passes (see SetPassTiming): one per pass, made at the first timed Dispatch; what they have
        // finished, collected after every Dispatch until TakePassTimes takes it.
        bool m_isPassTimingEnabled = false;
        std::vector<GPUFrameTimer> m_passTimers;
        std::vector<PassTime> m_passTimes;
    };
}
