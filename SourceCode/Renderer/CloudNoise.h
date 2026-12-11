#pragma once

#include <glm/vec3.hpp>

#include <cstdint>
#include <vector>

namespace Abomination::Renderer
{
    // The noise the volumetric clouds are cut from: 3D textures that repeat without a seam, made once when the game
    // starts. Two kinds of noise, as in the clouds of Horizon Zero Dawn (Schneider, "The Real-time Volumetric Cloudscapes
    // of Horizon Zero Dawn", 2015):
    //   - Perlin noise: smooth hills and valleys (gradient noise), the soft large forms;
    //   - Worley noise (cellular): random points in a grid of cells, and for every place how close the nearest point is,
    //     turned so that it is 1 at a point and 0 far from all of them: round lumps packed together, like the billows of
    //     a cumulus cloud.
    // Every function takes a point of one tile (0..1 along each axis, the whole texture) and repeats beyond it: a point
    // and the same point one tile farther give the same value, so the texture can be laid over the sky again and again.

    // Worley noise of cells x cells x cells cells over the tile: 1 at the random point of a cell, falling linearly to 0 at a
    // distance of one cell from every point. seed chooses the points.
    [[nodiscard]] float CalculateTiledWorley(const glm::vec3& point, int cells, std::uint32_t seed);

    // Perlin noise with period x period x period lattice cells over the tile: 0 at every corner of the lattice, about
    // -1..1 between (rarely beyond 0.9). seed chooses the gradients.
    [[nodiscard]] float CalculateTiledPerlin(const glm::vec3& point, int period, std::uint32_t seed);

    // The sizes of the textures of the game (texels on a side). 64^3 for the shape: 128^3 took 3 s on 8 cores (about
    // 350 cells of noise for every texel), 64^3 takes 0.4 s, and the detail texture brings the small forms anyway.
    inline constexpr int CloudShapeTextureSize = 64;
    inline constexpr int CloudDetailTextureSize = 32;

    // The shape of the clouds: size^3 texels of 4 channels (RGBA, values 0..1, x fastest, then y, then z).
    //   r: Perlin-Worley: 3 octaves of Perlin noise pushed up by Worley noise, so the soft forms get round billows;
    //   g, b, a: Worley noise of 3 octaves each, from 4, 8 and 16 cells on, to erode the forms by.
    [[nodiscard]] std::vector<float> GenerateCloudShapeNoise(int size);

    // The small details of the edges: size^3 texels of 4 channels, Worley noise of 3 octaves at 3 growing frequencies
    // (r, g, b; a repeats b).
    [[nodiscard]] std::vector<float> GenerateCloudDetailNoise(int size);

    // The size of the weather map (texels on a side).
    inline constexpr int CloudWeatherTextureSize = 256;

    // The weather map: how much of the sky is covered over every point of the ground, size x size texels of 1 channel
    // (0..1, x fastest, then y), repeating without a seam. 4 octaves of Perlin noise from 8 lattice cells across on, each
    // twice as fine and half as strong: large covered and clear areas with ragged borders.
    [[nodiscard]] std::vector<float> GenerateCloudWeather(int size);
}
