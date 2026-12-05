#pragma once

#include "Renderer/OpenGL/GLTexture.h"

#include <glm/vec3.hpp>

// The light probes of a level in video memory (see Baking/LightProbes.h): the baked light for the models, the monsters
// and the weapon, which have no lightmap. Lit.frag reads them at the position of every pixel in the world.
namespace Abomination::Renderer
{
    // A grid of probes as four 3D textures, one texel a probe: red, green and blue hold (a, b.x, b.y, b.z) of their color
    // (the light on a surface facing n is max(0, a + dot(b, n))), sun how much of the sun the probe sees (0..1).
    //
    // A point of the world (meters) is found in the textures at (point - corner) * scale: corner is where the box of the
    // textures begins (half a spacing before the first probe, as the center of a texel is half a texel into the
    // texture), scale is 1 / (spacing * the number of probes) on each axis.
    struct LightProbeVolume
    {
        GLTexture red;
        GLTexture green;
        GLTexture blue;
        GLTexture sun;
        glm::vec3 corner{0.0f};
        glm::vec3 scale{0.0f};
    };
}
