#pragma once

#include "Renderer/Camera/View.h"
#include "Renderer/Fog.h"
#include "Renderer/LevelSunShadow.h"
#include "Renderer/LightProbeVolume.h"
#include "Renderer/OpenGL/GLShaderProgram.h"
#include "Renderer/OpenGL/GLTexture.h"

#include <glm/mat4x4.hpp>

#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>

namespace Abomination::Renderer
{
    // The color of the fog in front of every pixel, lit by the light probes, computed once a frame in a small box of cells
    // that follows the camera ("froxels": voxels of the frustum, the shape the camera sees). The screen is cut into
    // Width x Height columns, every column into Depth slices along the depth, thinner near the eyes; a compute shader
    // (Shaders/FogVolume.comp) fills every cell with the average light of the fog between the eyes and the far side of
    // its slice. Then a pixel finds the light of the fog in front of it with one read (see CalculateFogColor of
    // Lit.frag), whatever the size of the window and however far it looks: walking along the way of every pixel instead
    // cost half the frame when the camera looked deep into the hall.
    //
    // 160 x 90 x 64 cells, 7 MB of video memory: at the size of the screen a cell is 12 pixels wide, and the depth of a
    // slice is about a tenth of its distance from the eyes (10 cm at 1 m, 1 m at 10 m), so the light changes smoothly
    // even where it changes at a door. Move-only.
    class FogVolume
    {
    public:
        static constexpr int Width = 160;
        static constexpr int Height = 90;
        static constexpr int Depth = 64;

        // Where the first slice ends and where the last one ends (meters in front of the eyes); the slices in between end
        // at depths growing by the same factor, (FarDepth / NearDepth) ^ (1 / 63) = 1.1. Beyond FarDepth the last slice is
        // used: so far away the fog hides almost everything anyway.
        static constexpr float NearDepth = 0.5f;
        static constexpr float FarDepth = 200.0f;

        // How much of the light of a slice comes from the frames before (the rest from this one). Every frame reads the
        // light at 4 points of a slice, a little moved from the last frame's; so the light of a cell is the average of
        // many more points over the last frames. With the same 4 points every frame, the edge of a beam fell into a cell
        // a meter deep differently as the camera moved, and the beams flickered at middle distances. The fog stands
        // still in the world, so the light of a cell of the last frame is found where the same point of the world was on
        // its screen. 0.9: a change shows almost whole in 20 frames (0.9 ^ 20 = 0.12), a third of a second.
        static constexpr float HistoryWeight = 0.9f;

        // Loads the compute shader from its file and creates the box in video memory. On failure the compiler log.
        [[nodiscard]] static std::expected<FogVolume, std::string> Create(const std::filesystem::path& computeShaderPath);

        // Fills the box for the frame seen through view: the fog of the frame lit by the probes of the level, and by the
        // sun (towardsSun, length 1) where levelSunShadow says it shines (nullptr: as much as the probes see of it, evenly).
        // forwardScattering is the g of the phase function of the sun, shaftStrength how sharply its beams stand out (see
        // ShadowSettings). With pixelShafts the beams are left to SunShafts, which draws them for every pixel: the box holds
        // only the even part of the sun where the shadow of the level covers the fog.
        void Update(const View& view, const LightProbeVolume& probes, const Fog& fog, const glm::vec3& towardsSun,
                    const LevelSunShadow* levelSunShadow, float forwardScattering, float shaftStrength, bool pixelShafts);

        // The box, as Lit.frag and Sprite.frag read it (a sampler3D, smoothly between the cells).
        [[nodiscard]] const GLTexture& GetTexture() const noexcept;

    private:
        FogVolume(GLShaderProgram program, GLTexture texture, GLTexture firstHistory, GLTexture secondHistory) noexcept;

        GLShaderProgram m_program;
        GLTexture m_texture;

        // The light of the slices of this frame and of the last one (see HistoryWeight), taking turns: each frame
        // writes the one the frame before read. The number of the frame chooses, and moves the points (see Update).
        GLTexture m_histories[2];
        std::uint32_t m_frameIndex = 0;

        // The matrix from the world to the screen of the last frame, to find its cells; none before the first frame.
        glm::mat4 m_previousWorldToScreen{1.0f};
        bool m_hasHistory = false;
    };
}
