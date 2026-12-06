#pragma once

// The lightmap of a level: a texture of how much light falls on every bit of its faces, baked before the game draws them
// (see Documentation/ARCHITECTURE.md, section 6, lightmaps). The level lays its faces out in it (World::LightmapAtlas);
// the Lit shader reads it at the lightmap coordinates of every vertex (MeshVertex::lightmapTexCoord).
namespace Abomination::Renderer
{
    // The width and height of the lightmap in luxels ("light texels"): 4096 x 4096 holds about 16 million, 64 MB of video
    // memory at 4 bytes a luxel.
    inline constexpr int LightmapAtlasSize = 4096;
}
