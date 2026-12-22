#pragma once

#include "Renderer/OpenGL/GLShaderProgram.h"
#include "Renderer/OpenGL/GLTexture.h"

#include <glm/vec3.hpp>

#include <cstdint>

// The light probes of a level in video memory (see Baking/LightProbes.h): the baked light for the models, the monsters
// and the weapon, which have no lightmap. Lit.frag reads them at the position of every pixel in the world.
namespace Abomination::Renderer
{
    // A grid of probes as five 3D textures, one texel a probe: red, green and blue hold (a, b.x, b.y, b.z) of their color
    // (the light on a surface facing n is max(0, a + dot(b, n))), sun how much of the sun the probe sees (0..1), fog
    // how brightly fog is lit there by the sky and the faces around, without the sun, compared with all the light of the
    // fog in the open air of the level (rgb; see Baking::CalculateProbeFogLight and Baking::CalculateOpenAirFogLight).
    // The sun the fog volume adds itself, exactly where it shines (see FogVolume): fogSunLight on the same scale, so in
    // the open air the two make 1, where fog has the color of the map. The fourth number of fog is how much of the sun the
    // probe sees under the open sky (0 under a roof, see Baking::CalculateOpenSun): the sun of the fog without the beams.
    //
    // The textures hold two grids (see Baking::BakeResult): the fine one (a probe every meter over the area of the fights)
    // and after it along z the coarse one (every 4 m over the whole level; none in a level that has only one grid). The
    // smaller of the two is padded to the width and height of the larger. A point of the world (meters) is found in a grid
    // at (point - corner) * scale texels: corner is where the box of the grid begins (half a spacing before its first
    // probe, as the center of a texel is half a texel into it), scale is 1 / its spacing. The shaders take the fine grid
    // where it covers the point, the coarse one elsewhere (see FindProbes in Lit.frag).
    struct LightProbeVolume
    {
        GLTexture red;
        GLTexture green;
        GLTexture blue;
        GLTexture sun;
        GLTexture fog;
        glm::vec3 corner{0.0f};
        glm::vec3 scale{0.0f};
        glm::vec3 fineSize{0.0f};
        glm::vec3 coarseCorner{0.0f};
        glm::vec3 coarseScale{0.0f};
        glm::vec3 coarseSize{0.0f};
        glm::vec3 fogSunLight{0.0f};
    };

    // Where a shader takes the two grids of the probes (see FindProbes in Lit.frag): the locations of its uniforms.
    struct ProbeGridUniforms
    {
        std::uint32_t corner = 0;
        std::uint32_t scale = 0;
        std::uint32_t coarseCorner = 0;
        std::uint32_t coarseScale = 0;
        std::uint32_t fineSize = 0;
        std::uint32_t coarseSize = 0;
    };

    // Sets the uniforms of the grids of probes on program (which is in use).
    inline void SetProbeGridUniforms(const GLShaderProgram& program, const LightProbeVolume& probes,
                                     const ProbeGridUniforms& uniforms)
    {
        program.SetUniform(uniforms.corner, probes.corner);
        program.SetUniform(uniforms.scale, probes.scale);
        program.SetUniform(uniforms.coarseCorner, probes.coarseCorner);
        program.SetUniform(uniforms.coarseScale, probes.coarseScale);
        program.SetUniform(uniforms.fineSize, probes.fineSize);
        program.SetUniform(uniforms.coarseSize, probes.coarseSize);
    }
}
