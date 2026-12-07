#version 460 core

// The shadow map keeps only the depth, which the GPU writes by itself; this shader only throws away the texels a texture
// cuts out (alpha below the cutoff, as Lit.frag does), so the holes of a grille and the gaps between blades of grass let
// the light through.

layout(location = 0) in vec2 TexCoord;

layout(binding = 0) uniform sampler2D uniAlbedoTexture;
layout(location = 4) uniform vec4 uniBaseColorFactor;

const float AlphaCutoff = 0.5;

void main()
{
    if (texture(uniAlbedoTexture, TexCoord).a * uniBaseColorFactor.a < AlphaCutoff)
        discard;
}
