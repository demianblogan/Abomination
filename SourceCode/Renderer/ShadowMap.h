#pragma once

#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <cstdint>

// Shadows of a light that moves (see Documentation/ARCHITECTURE.md, section 6, shadows): the static lights have theirs
// baked into the lightmap, but the flashlight moves with the player every frame, so its shadows are drawn every frame.
//
// A shadow map: the scene is drawn from the light, as if the light were a camera, keeping only the depth of every pixel:
// how far from the light the nearest surface in that direction is. Then, lighting a pixel of the real view, the shader
// finds where that pixel falls in the shadow map: if the map holds a nearer surface there, something stands between the
// pixel and the light, and the pixel is in shadow.
namespace Abomination::Renderer
{
    // How far the near plane of the camera of a spot light is from it (meters): nothing nearer throws a shadow. Small, so
    // the hand in front of the flashlight would; not too small, or the depth loses precision far away.
    inline constexpr float ShadowNearPlane = 0.05f;

    // The matrix of the camera of a spot light at position, shining along Core::LocalForward turned by rotation: the view
    // from the light times a perspective projection that holds its whole cone (outerConeAngle from the axis, radians, a
    // little more so the soft edge is in), out to its range (meters). It takes a point of the world to the clip space of the
    // light: x and y from -1 to 1 across the shadow map, z its depth.
    [[nodiscard]] glm::mat4 CalculateSpotShadowMatrix(const glm::vec3& position, const glm::quat& rotation,
                                                      float outerConeAngle, float range);

    // How far along the sun the camera of the sun's shadow map sees on either side of the middle of its area (meters): from
    // the highest roof that may throw a shadow into it to below the lowest floor.
    inline constexpr float SunShadowDepth = 60.0f;

    // The matrix of the camera of the sun for a square area halfSize meters on either side of center, seen from the sun
    // (towardsSun, length 1): an orthographic projection, the sun being so far that its rays are parallel. mapSize is the
    // size of the shadow map in pixels: the area is moved only in whole texels of the map (in the plane of the map), so
    // while the eyes move the texels stay where they are on the ground and the edges of the shadows do not shimmer.
    [[nodiscard]] glm::mat4 CalculateSunShadowMatrix(const glm::vec3& center, const glm::vec3& towardsSun, float halfSize,
                                                     int mapSize);

    // The matrix of the camera of the sun (towardsSun, length 1) that sees the whole box from boxMinimum to boxMaximum
    // (meters): an orthographic projection just large enough for the 8 corners of the box, its near and far planes at the
    // nearest and farthest of them. For the shadow map of the whole level, drawn once (see LevelSunShadow).
    [[nodiscard]] glm::mat4 CalculateBoxSunShadowMatrix(const glm::vec3& towardsSun, const glm::vec3& boxMinimum,
                                                        const glm::vec3& boxMaximum);

    // The texture of a shadow map and the framebuffer that draws into it. A square depth texture (GL_DEPTH_COMPONENT32F)
    // read by the shader as a sampler2DShadow: it compares the depth it is given with the depth stored, and with linear
    // filtering returns how many of the 4 nearest texels are lit (0, 0.25 ... 1), a soft step instead of a hard one; the
    // shader averages a few such reads around the pixel (PCF, percentage-closer filtering) for a soft edge. Requires a
    // current OpenGL context. Move-only.
    class ShadowMap
    {
    public:
        ShadowMap() = default;
        ShadowMap(const ShadowMap&) = delete;
        ShadowMap& operator=(const ShadowMap&) = delete;
        ShadowMap(ShadowMap&& other) noexcept;
        ShadowMap& operator=(ShadowMap&& other) noexcept;
        ~ShadowMap();

        // Draws go into the shadow map from now on: made at the first call, made again when size (pixels on a side,
        // above 0) changes; the viewport covers it, and its depth is cleared to the farthest.
        void Begin(int size);

        // Connects the depth texture to a texture unit, for the shader that reads it (see layout(binding = N)).
        void BindTexture(std::uint32_t unit) const;

        [[nodiscard]] int GetSize() const noexcept;

    private:
        // Deletes the OpenGL objects (nothing for 0, a moved-from object).
        void Release() noexcept;

        std::uint32_t m_framebufferID = 0;
        std::uint32_t m_depthTextureID = 0;
        int m_size = 0;
    };
}
