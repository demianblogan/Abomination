#pragma once

#include "Renderer/OpenGL/GLShaderProgram.h"
#include "Renderer/OpenGL/GLTexture.h"
#include "Renderer/RenderSettings.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

#include <expected>
#include <filesystem>
#include <optional>
#include <string>

namespace Abomination::Renderer
{
    class SceneFramebuffer;

    // Camera motion blur: what the turning and running of the player move across the screen is smeared along its way, as
    // a camera smears it while its shutter is open (MotionBlur.comp). Only the motion of the camera: the place every pixel
    // had a frame ago comes from its depth and the cameras of both frames (see CalculatePixelMotion), so no buffer of the
    // motion of every object is needed. An option, off by default: many players do not like it in a shooter.
    //
    // After the world, the sky and the effects, before the weapon in the hands (it moves with the eyes and stays sharp)
    // and before bloom. Requires a current OpenGL context. Move-only.
    class MotionBlur
    {
    public:
        // Where the point of the screen at coordinates (0..1) with depth (0..1, as the depth buffer has it) was on the
        // screen of the last frame (0..1), given the matrix from this frame to the last one (see Apply). The same as
        // MotionBlur.comp. Needs no OpenGL, tested.
        [[nodiscard]] static glm::vec2 CalculatePreviousCoordinates(const glm::mat4& currentToPrevious,
                                                                    const glm::vec2& coordinates, float depth) noexcept;

        // Loads the compute shader from its file. On failure the compiler log.
        [[nodiscard]] static std::expected<MotionBlur, std::string> Create(const std::filesystem::path& shaderPath);

        // Smears the scene along the motion of the camera since the last frame: viewProjection is the camera of this
        // frame (projection times view). With settings off, or at the first frame, the scene stays as it is; the camera is
        // remembered either way, so turning it on does not smear a jump.
        void Apply(SceneFramebuffer& scene, const glm::mat4& viewProjection, const MotionBlurSettings& settings);

    private:
        explicit MotionBlur(GLShaderProgram program) noexcept;

        GLShaderProgram m_program;

        // The smeared scene, of the size of the scene: copied back into it (the shader reads the neighbours of every pixel,
        // so it cannot write into the scene it reads).
        std::optional<GLTexture> m_blurred;

        // The camera of the last frame, and whether there was one.
        glm::mat4 m_previousViewProjection{1.0f};
        bool m_hasPrevious = false;
    };
}
