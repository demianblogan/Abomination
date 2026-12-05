#pragma once

// The lightmap of a level: a texture of how much light falls on every bit of its faces, baked before the game draws them
// (see Documentation/ARCHITECTURE.md, section 6, lightmaps). The level lays its faces out in it (World::LightmapAtlas);
// the Lit shader reads it at the lightmap coordinates of every vertex (MeshVertex::lightmapTexCoord).
namespace Abomination::Renderer
{
    // The width and height of the lightmap in luxels ("light texels"): 2048 x 2048 holds about four million.
    inline constexpr int LightmapAtlasSize = 2048;
}
