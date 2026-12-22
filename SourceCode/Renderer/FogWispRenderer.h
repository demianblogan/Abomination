#pragma once

#include "Renderer/Camera/View.h"
#include "Renderer/Fog.h"
#include "Renderer/OpenGL/GLBuffer.h"
#include "Renderer/OpenGL/GLShaderProgram.h"
#include "Renderer/OpenGL/GLTexture.h"
#include "Renderer/OpenGL/GLVertexArray.h"
#include "Renderer/SceneDepthCopy.h"
#include "Renderer/SceneFramebuffer.h"

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <cstddef>
#include <span>

namespace Abomination::Renderer
{
    // A wisp of fog as FogWisp.vert reads it (std430: four floats after four floats): a low dome lying on the ground.
    struct FogWispVolume
    {
        // xyz the middle of its foot in the world, w how high it reaches over it (meters).
        glm::vec4 footAndHeight{0.0f, 0.0f, 0.0f, 1.0f};

        // xy how far it reaches along its two level axes (meters), zw the cosine and sine of its turn around the vertical.
        glm::vec4 reachAndTurn{1.0f, 1.0f, 1.0f, 0.0f};

        // xy which part of the noise it shows, z how much fog it holds (per meter, where it is thickest), w unused.
        glm::vec4 patternAndDensity{0.0f};
    };

    // Draws wisps of fog as volumes, over the finished opaque scene (see FogWisp.frag): the box around every wisp is drawn,
    // and each of its pixels adds up the fog on its way through the wisp, up to the depth of the scene. Requires a current
    // OpenGL context. Move-only.
    class FogWispRenderer
    {
    public:
        // More are never drawn.
        static constexpr std::size_t MaximumWispCount = 256;

        FogWispRenderer();

        // Draws wisps (the farthest first) into scene, which is bound and sceneWidth x sceneHeight pixels, with program
        // (Shaders/FogWisp). noise: Textures/Effects/FogNoise. fog: the fog of the map, whose color the wisps have, times
        // brightness; fogVolume: how brightly it is lit (see FogVolume), or nullptr. windTime: see
        // SceneLighting::windTime. Returns the number of draw calls.
        int Draw(std::span<const FogWispVolume> wisps, const View& view, const SceneFramebuffer& scene, int sceneWidth,
                 int sceneHeight, const GLShaderProgram& program, const GLTexture& noise, const Fog& fog, float brightness,
                 const GLTexture* fogVolume, float windTime);

    private:
        GLBuffer m_wispBuffer;

        // Without attributes: the corners of the boxes come from the shader. OpenGL draws nothing without a vertex array.
        GLVertexArray m_vertexArray;

        SceneDepthCopy m_sceneDepth;
    };
}
