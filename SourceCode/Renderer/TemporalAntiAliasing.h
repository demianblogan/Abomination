#pragma once

#include "Renderer/OpenGL/GLShaderProgram.h"
#include "Renderer/OpenGL/GLTexture.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>

namespace Abomination::Renderer
{
    class SceneFramebuffer;

    // Temporal anti-aliasing (TAA, TemporalAntiAliasing.comp). Every frame the camera is moved by a different fraction of
    // a pixel (the jitter), so an edge covers a pixel a little more in one frame and a little less in the next; the frames
    // are blended over time, and the pixel ends up with how much of it the edge really covers: a smooth edge, also where
    // a stair thinner than a pixel flickered under FXAA.
    // The frames before are not where this one is: the camera moved. The place of every pixel a frame ago comes from its
    // depth and the cameras of both frames, like the motion blur (see MotionBlur): the motion of the camera only. What
    // the camera does not explain (a dog running, a flame changing) would leave a ghost behind it; so the old color is
    // kept within the colors around the pixel in the new frame (clipped to their box), and a ghost has no room.
    //
    // Two steps a frame: CaptureMotion after the world, before the weapon in the hands clears the depth of the world;
    // Resolve after the weapon, before the eye adaptation and the bloom. Requires a current OpenGL context. Move-only.
    class TemporalAntiAliasing
    {
    public:
        // How many jitters go round before they repeat.
        static constexpr int JitterCount = 8;

        // The jitter of a frame, in pixels (-0.5..0.5 each way): the Halton sequence of bases 2 and 3, which spreads
        // the points over the pixel evenly however many of them are taken. Needs no OpenGL, tested.
        [[nodiscard]] static glm::vec2 CalculateJitter(std::uint32_t frameIndex) noexcept;

        // A jitter in pixels as a shift of the screen in the -1..1 of OpenGL, on a picture of width x height pixels (one
        // pixel is 2 / width of it across). Needs no OpenGL, tested.
        [[nodiscard]] static glm::vec2 ToScreenShift(const glm::vec2& jitter, int width, int height) noexcept;

        // The projection with everything it shows shifted on the screen by screenShift (see ToScreenShift): the picture
        // slides, the view does not turn. Needs no OpenGL, tested.
        [[nodiscard]] static glm::mat4 JitterProjection(const glm::mat4& projection, const glm::vec2& screenShift) noexcept;

        // From a point of this frame (x and y of the screen and its depth, -1..1 each) to the screen of the last frame:
        // the inverse of this frame's camera, then the last frame's (projection times view each). A camera standing still
        // gives exactly no motion. Needs no OpenGL, tested.
        [[nodiscard]] static glm::mat4 CalculateCurrentToPrevious(const glm::mat4& previous, const glm::mat4& current) noexcept;

        // Loads the compute shader from its file. On failure the compiler log.
        [[nodiscard]] static std::expected<TemporalAntiAliasing, std::string> Create(
            const std::filesystem::path& shaderPath);

        // The jitter of this frame in pixels (see CalculateJitter); moves on to the next one at Resolve.
        [[nodiscard]] glm::vec2 GetJitter() const noexcept;

        // Right before the scene is begun (SceneFramebuffer::Begin, which clears it) at width x height pixels: the scene
        // is drawn into a picture of its own, so the result of the last frame, which the scene shows until now, is kept
        // as the history (see Resolve). After Begin it would be the history no longer: cleared to the color of the
        // background, every frame, and the picture blended into that came out dark, foggy and shimmering.
        void BeginFrame(SceneFramebuffer& scene, int width, int height);

        // Where every pixel of the scene was a frame ago, from the depth of the world: viewProjection is the camera of this
        // frame without its jitter (the jitter is not a motion), plus how far it moved with its object (see
        // SceneFramebuffer::GetObjectMotion), if the depth prepass wrote that. Before the weapon clears the depth.
        void CaptureMotion(const SceneFramebuffer& scene, const glm::mat4& viewProjection);

        // On the pixels of the weapon in the hands, drawn after CaptureMotion, how far they moved with it: from the motion
        // DrawWeaponViewModel drew into SceneFramebuffer::GetObjectMotion. After the weapon, before Resolve.
        // Also puts the weapon into the depth of the world kept for FSR 3 (see GetDepth), at the depths the projection of
        // the world (worldProjection) gives its distances, which the projection of the weapon (weaponProjection) wrote.
        void CaptureWeaponMotion(const SceneFramebuffer& scene, const glm::mat4& weaponProjection,
                                 const glm::mat4& worldProjection);

        // The camera of the last frame without its jitter: the one the depth prepass sees the places of the frame before by
        // (see MeshSelection::previousViewProjection). This frame's before the first.
        [[nodiscard]] glm::mat4 GetPreviousViewProjection(const glm::mat4& viewProjection) const noexcept
        {
            return m_hasPrevious ? m_previousViewProjection : viewProjection;
        }

        // Blends the scene into the frames before and writes the result back into the scene. hasWeaponLayer: the weapon in
        // the hands was drawn over the world after CaptureMotion; its pixels (those with a depth now) move with the eyes,
        // not with the world. Forgets the frames before when the size of the scene changed or it was off.
        void Resolve(SceneFramebuffer& scene, bool hasWeaponLayer);

        // Where every pixel was a frame ago, as CaptureMotion measured it (FSR 3 works from it too); none before the first.
        [[nodiscard]] const GLTexture* GetMotion() const noexcept { return m_motion.has_value() ? &*m_motion : nullptr; }

        // The depth of the world as CaptureMotion found it, before the weapon cleared it, with the weapon put back by
        // CaptureWeaponMotion: FSR 3 sees by it what came into view (the depth of the scene at its time is the weapon's
        // alone). None before the first.
        [[nodiscard]] const GLTexture* GetDepth() const noexcept { return m_depth.has_value() ? &*m_depth : nullptr; }

        // Forgets the frames before: the next Resolve starts again from its own frame (the view jumped: a new level, the
        // menu, a frame without it).
        void Reset() noexcept;

        // Forgets only its own frames before, not the camera of the last frame: FSR 3 blends the frames in its place, and
        // still needs the motion of every pixel (CaptureMotion), the camera moving included.
        void ForgetHistory() noexcept { m_hasHistory = false; }

    private:
        explicit TemporalAntiAliasing(GLShaderProgram program) noexcept;

        GLShaderProgram m_program;

        // Where every pixel was a frame ago (rg: the coordinates there minus here), the picture the result is written into,
        // and the result of the last frame (the history). Nothing is copied: the result is swapped into the scene for the
        // passes after (Resolve), and at the next frame the scene is swapped with the history (BeginFrame): three pictures
        // go round, the one drawn into, the history and the one written into.
        std::optional<GLTexture> m_motion;
        std::optional<GLTexture> m_depth;
        std::optional<GLTexture> m_result;
        std::optional<GLTexture> m_history;
        bool m_hasHistory = false;

        // The camera of the last frame, without its jitter, and whether there was one.
        glm::mat4 m_previousViewProjection{1.0f};
        bool m_hasPrevious = false;

        std::uint32_t m_frameIndex = 0;
    };
}
