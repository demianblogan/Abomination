#pragma once

#include "Renderer/OpenGL/GLShaderProgram.h"
#include "Renderer/OpenGL/GLVertexArray.h"

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <cstdint>

namespace Abomination::Renderer
{
    // What a segment of the weapon wheel shows (see WeaponWheelPicture).
    enum class WheelSegmentLook : std::uint8_t
    {
        // No weapon: dark and empty.
        Locked,
        // A weapon: rusty iron.
        Ready,
        // A weapon with no ammunition: grey.
        Empty,
    };

    // The ring of the weapon wheel as it is to be drawn this frame (Gameplay::WeaponWheel turned into what the shader
    // needs; the icons, numbers and ammunition over it are the HUD's). Positions and sizes are in pixels of the screen,
    // y down from its top.
    struct WeaponWheelPicture
    {
        static constexpr int SegmentCount = 8;

        glm::vec2 center{0.0f};
        float outerRadius = 0.0f;
        float innerRadius = 0.0f;

        // How big a pixel of the pixel art of the ring is.
        float pixelSize = 1.0f;

        // 0..1: the ring grows from 85% and fades in as it opens.
        float openness = 0.0f;

        // Per segment: what it shows, how far it is slid out and lit up (0..1, the chosen one), and how far it has
        // appeared (0..1).
        std::array<WheelSegmentLook, SegmentCount> looks{};
        std::array<float, SegmentCount> lifts{};
        std::array<float, SegmentCount> reveals{};

        // The segment of the weapon in the hands (a light inner border), or -1.
        int heldSegment = -1;

        // The direction the mouse points in (radians clockwise from the top), shown by a small mark on the inner edge
        // when isPointerShown.
        float pointerAngle = 0.0f;
        bool isPointerShown = false;
    };

    // Draws the ring of the weapon wheel over the screen: one quad over it, its pixel art made in the fragment shader
    // (Shaders/WeaponWheel), so any number of segments slide and light up without textures. Blended over what is there.
    class WeaponWheelRenderer
    {
    public:
        // Draws picture onto the screen bound now, of screenSize pixels. Returns the number of draw calls (0 or 1).
        int Draw(const WeaponWheelPicture& picture, glm::vec2 screenSize, const GLShaderProgram& program) const;

    private:
        // No vertex buffer: the vertex shader makes the corners of the quad from gl_VertexID.
        GLVertexArray m_emptyVertexArray;
    };
}
