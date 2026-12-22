#pragma once

#include "Renderer/Assets/TextureStore.h"
#include "Renderer/Fog.h"
#include "Renderer/LightProbeVolume.h"
#include "Renderer/OpenGL/GLTexture.h"
#include "Renderer/OpenGL/GLBuffer.h"
#include "Renderer/OpenGL/GLShaderProgram.h"
#include "Renderer/OpenGL/GLVertexArray.h"
#include "Renderer/Sprites/SpriteBatch.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cstddef>
#include <vector>

namespace Abomination::Renderer
{
    // The exposure Present will multiply the scene by (see SceneFramebuffer::Present): the multiplier of the stops of the
    // Renderer window (0: none given), and whether the exposure of eye adaptation comes on top of it (its buffer must be
    // bound, see EyeAdaptation::BindState). The covering sprites drawn with it (not the additive ones) are divided by it,
    // so they look the same on the screen in the dark hall and in the bright courtyard: things that belong to the eye of
    // the player, not to the light of the place (the trail of the axe).
    struct ScreenExposure
    {
        float multiplier = 0.0f;
        bool usesEyeAdaptation = false;
    };

    // Draws the sprites of a SpriteBatch: particles, the muzzle flash, marks on walls.
    //
    // Sprites are drawn after the solid world with the depth test on, so walls in front of them hide them, but without
    // writing depth, so a sprite never hides another sprite (they are see-through). Alpha sprites are drawn first, sorted
    // from the farthest to the nearest (a see-through surface must be drawn over what is behind it, never under it); then
    // additive sprites, in any order. Consecutive sprites with the same texture and blend are drawn with one call.
    //
    // Solid sprites are drawn by a call of Draw of their own, right after the solid world, with the program
    // Shaders/Sprite#SOLID: they write the depth and their motion (see SpriteBlend::Solid).
    //
    // Every sprite becomes 2 triangles in one dynamic vertex buffer reused every frame, which grows when a frame has more
    // sprites than fit. Requires a current OpenGL context. Move-only.
    class SpriteRenderer
    {
    public:
        SpriteRenderer();

        // Draws the sprites with the program (Shaders/Sprite), seen through the view and projection matrices. Billboards
        // are turned to face the camera of viewMatrix. fog covers them like the world (no fog: the default), seen from eyes
        // at cameraHeight in the world; the fog volume of the frame (if any, see FogVolume) lights that fog as in front of
        // the world, read at the pixels of a scene of 1 / inverseScreenSize pixels. The light probes of the level (if any)
        // light the sprites that cover, with the light of the sun probeSunColor (see Sprite.frag). Returns the number of
        // draw calls. exposureToCancel: see ScreenExposure (none by default: the sprites are exposed like the world).
        // previousViewProjection: for solid sprites, the camera of the frame before without its jitter (see
        // TemporalAntiAliasing::GetPreviousViewProjection).
        int Draw(const SpriteBatch& batch, const glm::mat4& viewMatrix, const glm::mat4& projectionMatrix,
                 const TextureStore& textures, const GLShaderProgram& program, const Fog& fog = {},
                 float cameraHeight = 0.0f, const GLTexture* fogVolume = nullptr,
                 const glm::vec2& inverseScreenSize = glm::vec2(0.0f), const LightProbeVolume* probes = nullptr,
                 const glm::vec3& probeSunColor = glm::vec3(0.0f), const ScreenExposure& exposureToCancel = {},
                 const glm::mat4* previousViewProjection = nullptr);

    private:
        struct SpriteVertex
        {
            glm::vec3 position{0.0f};
            glm::vec2 texCoord{0.0f};
            glm::vec4 color{1.0f};

            // Where the corner was the frame before: read for solid sprites only.
            glm::vec3 previousPosition{0.0f};
        };

        // Creates the buffer for vertexCapacity vertices and connects it to the vertex array.
        void CreateBuffer(std::size_t vertexCapacity);

        // Kept between frames so their memory is reused.
        std::vector<const Sprite*> m_order;
        std::vector<SpriteVertex> m_vertices;
        std::size_t m_vertexCapacity = 0;

        // The vertex array only refers to the buffer, so it is declared after it and destroyed before it.
        GLBuffer m_vertexBuffer;
        GLVertexArray m_vertexArray;
    };
}
