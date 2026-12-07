#version 460 core

// The shadow map keeps only the depth, which the GPU writes by itself; this shader throws away the texels a texture cuts
// out (alpha below the cutoff, as Lit.frag does), so the holes of a grille and the gaps between blades of grass let the
// light through.
//
// Drawing the stained glass of the level for the sun (see Renderer::LevelSunShadow), it also writes the color the glass
// lets through, as the bake counts it (see Baking::BakeScene::faceTransmittances): every texel its own color, the whole
// picture made as bright as uniTransmission in the brightest color of its average. Into a shadow map without a color
// attachment the color goes nowhere.

layout(location = 0) in vec2 TexCoord;

layout(binding = 0) uniform sampler2D uniAlbedoTexture;
layout(location = 4) uniform vec4 uniBaseColorFactor;

// How much of the light the glass lets through (Renderer::GlassClarity); 0 for everything else.
layout(location = 35) uniform float uniTransmission;

layout(location = 0) out vec4 Transmission;

const float AlphaCutoff = 0.5;

void main()
{
    vec4 color = texture(uniAlbedoTexture, TexCoord) * uniBaseColorFactor;
    if (color.a < AlphaCutoff)
        discard;

    // The smallest mipmap level (1 x 1 texel) is the average of the texture.
    vec3 average = textureLod(uniAlbedoTexture, vec2(0.5), 16.0).rgb;
    float brightest = max(max(average.r, average.g), max(average.b, 0.001));
    Transmission = vec4(min(color.rgb * (uniTransmission / brightest), vec3(1.0)), 1.0);
}
