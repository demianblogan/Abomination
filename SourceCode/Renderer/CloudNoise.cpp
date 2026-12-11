#include "Renderer/CloudNoise.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <thread>

namespace Abomination::Renderer
{
    namespace
    {
        // A cell of a lattice wrapped around the tile: cell -1 is the last one, cell `count` the first.
        int Wrap(int cell, int count)
        {
            const int wrapped = cell % count;
            return wrapped < 0 ? wrapped + count : wrapped;
        }

        // A random-looking number for a cell of the lattice and a seed, the same every time (the PCG hash, Jarzynski and
        // Olano 2020: a few multiplications and shifts that mix every bit of the input into every bit of the output).
        std::uint32_t Hash(int x, int y, int z, std::uint32_t seed)
        {
            std::uint32_t value = static_cast<std::uint32_t>(x) * 73856093u ^ static_cast<std::uint32_t>(y) * 19349663u ^
                                  static_cast<std::uint32_t>(z) * 83492791u ^ seed * 2654435761u;
            value = value * 747796405u + 2891336453u;
            value = ((value >> ((value >> 28u) + 4u)) ^ value) * 277803737u;
            return (value >> 22u) ^ value;
        }

        // Three numbers 0..1 from a hash: its bits taken apart, 10 for each.
        glm::vec3 HashToPoint(std::uint32_t hash)
        {
            return glm::vec3(static_cast<float>(hash & 1023u), static_cast<float>((hash >> 10u) & 1023u),
                             static_cast<float>((hash >> 20u) & 1023u)) /
                   1023.0f;
        }

        // The quintic curve of Perlin's improved noise: 0 at 0 and 1 at 1 with no change of slope or curvature at the
        // ends, so the noise has no creases along the lattice.
        float Fade(float t)
        {
            return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
        }

        // Octaves of noise added together, each at twice the frequency and half the weight of the one before (fractal
        // Brownian motion): large forms with smaller ones on them. Divided by the sum of the weights.
        template <typename Octave>
        float SumOctaves(const Octave& octave, int octaveCount)
        {
            float sum = 0.0f;
            float weight = 1.0f;
            float weights = 0.0f;
            for (int index = 0; index < octaveCount; ++index)
            {
                sum += weight * octave(index);
                weights += weight;
                weight *= 0.5f;
            }
            return sum / weights;
        }

        // Moves value from the range low..high into newLow..newHigh (not clamped).
        float Remap(float value, float low, float high, float newLow, float newHigh)
        {
            return newLow + (value - low) / (high - low) * (newHigh - newLow);
        }

        // Fills size^3 texels of 4 channels, calling texel(point, channels) for every one with its point in the tile
        // (the middle of the texel). The slices along z are shared among the cores: 128^3 texels take a second on one.
        template <typename Texel>
        std::vector<float> GenerateTexels(int size, const Texel& texel)
        {
            const std::size_t side = static_cast<std::size_t>(size);
            std::vector<float> texels(side * side * side * 4);
            std::atomic<int> nextSlice{0};
            const auto work = [&]()
            {
                for (int z = nextSlice++; z < size; z = nextSlice++)
                    for (int y = 0; y < size; ++y)
                        for (int x = 0; x < size; ++x)
                        {
                            const glm::vec3 point = (glm::vec3(x, y, z) + 0.5f) / static_cast<float>(size);
                            const std::size_t index = ((static_cast<std::size_t>(z) * side + static_cast<std::size_t>(y)) *
                                                           side +
                                                       static_cast<std::size_t>(x)) *
                                                      4;
                            texel(point, &texels[index]);
                        }
            };
            {
                std::vector<std::jthread> workers;
                const unsigned threadCount = std::max(1u, std::thread::hardware_concurrency());
                for (unsigned index = 0; index < threadCount; ++index)
                    workers.emplace_back(work);
            }
            return texels;
        }

        // Worley noise of 3 octaves from `cells` cells on: the large lumps with smaller ones on them.
        float CalculateWorleyOctaves(const glm::vec3& point, int cells, std::uint32_t seed)
        {
            return SumOctaves([&](int octave) { return CalculateTiledWorley(point, cells << octave, seed + octave); }, 3);
        }
    }

    float CalculateTiledWorley(const glm::vec3& point, int cells, std::uint32_t seed)
    {
        // The cell of the point and its 26 neighbours: the nearest random point is always in one of them (each cell has
        // one point somewhere inside it, so a point farther than one cell around is never the nearest).
        const glm::vec3 inCells = point * static_cast<float>(cells);
        const glm::vec3 cell = glm::floor(inCells);
        float nearestSquared = 1.0f;
        for (int dz = -1; dz <= 1; ++dz)
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx)
                {
                    const glm::vec3 neighbour = cell + glm::vec3(dx, dy, dz);
                    const std::uint32_t hash = Hash(Wrap(static_cast<int>(neighbour.x), cells),
                                                    Wrap(static_cast<int>(neighbour.y), cells),
                                                    Wrap(static_cast<int>(neighbour.z), cells), seed);
                    const glm::vec3 offset = neighbour + HashToPoint(hash) - inCells;
                    nearestSquared = std::min(nearestSquared, glm::dot(offset, offset));
                }
        // The square root only once, of the nearest: comparing squared distances picks the same point.
        return 1.0f - std::sqrt(nearestSquared);
    }

    float CalculateTiledPerlin(const glm::vec3& point, int period, std::uint32_t seed)
    {
        // The 8 corners of the lattice cell around the point; each has a random direction (its gradient), and gives the
        // height of the plane through it tilted along that direction: the dot product of the gradient with the way from
        // the corner to the point. The 8 heights are blended by how close the point is to each corner (Fade).
        const glm::vec3 inLattice = point * static_cast<float>(period);
        const glm::vec3 corner = glm::floor(inLattice);
        const glm::vec3 inside = inLattice - corner;
        const glm::vec3 blend(Fade(inside.x), Fade(inside.y), Fade(inside.z));
        float value = 0.0f;
        for (int dz = 0; dz <= 1; ++dz)
            for (int dy = 0; dy <= 1; ++dy)
                for (int dx = 0; dx <= 1; ++dx)
                {
                    const std::uint32_t hash = Hash(Wrap(static_cast<int>(corner.x) + dx, period),
                                                    Wrap(static_cast<int>(corner.y) + dy, period),
                                                    Wrap(static_cast<int>(corner.z) + dz, period), seed);
                    const glm::vec3 gradient = glm::normalize(HashToPoint(hash) * 2.0f - 1.0f + glm::vec3(1e-4f));
                    const float height = glm::dot(gradient, inside - glm::vec3(dx, dy, dz));
                    const float weight = (dx != 0 ? blend.x : 1.0f - blend.x) * (dy != 0 ? blend.y : 1.0f - blend.y) *
                                         (dz != 0 ? blend.z : 1.0f - blend.z);
                    value += weight * height;
                }
        // The heights of a unit gradient reach at most sqrt(3) / 2 in a cell: scaled towards -1..1.
        return value * 1.5f;
    }

    std::vector<float> GenerateCloudShapeNoise(int size)
    {
        constexpr int PerlinPeriod = 4;
        constexpr int WorleyCells = 4;
        constexpr std::uint32_t PerlinSeed = 1;
        constexpr std::uint32_t WorleySeed = 100;
        return GenerateTexels(size, [](const glm::vec3& point, float* channels)
        {
            // Perlin of 3 octaves in 0..1, then pushed up towards 1 by the Worley noise: where the Worley lumps are, the
            // Perlin valleys fill up (Remap of the Perlin value from 0..1 into worley..1), so the forms get round billows
            // and keep the soft large shape of the Perlin noise between them.
            const float perlin = std::clamp(
                SumOctaves([&](int octave) { return CalculateTiledPerlin(point, PerlinPeriod << octave, PerlinSeed + octave); },
                           3) * 0.5f +
                    0.5f,
                0.0f, 1.0f);
            const float worley = CalculateWorleyOctaves(point, WorleyCells, WorleySeed);
            channels[0] = std::clamp(Remap(perlin, 0.0f, 1.0f, worley, 1.0f), 0.0f, 1.0f);
            channels[1] = CalculateWorleyOctaves(point, WorleyCells, WorleySeed + 10);
            channels[2] = CalculateWorleyOctaves(point, WorleyCells * 2, WorleySeed + 20);
            channels[3] = CalculateWorleyOctaves(point, WorleyCells * 4, WorleySeed + 30);
        });
    }

    std::vector<float> GenerateCloudDetailNoise(int size)
    {
        constexpr int WorleyCells = 2;
        constexpr std::uint32_t WorleySeed = 200;
        return GenerateTexels(size, [](const glm::vec3& point, float* channels)
        {
            channels[0] = CalculateWorleyOctaves(point, WorleyCells, WorleySeed);
            channels[1] = CalculateWorleyOctaves(point, WorleyCells * 2, WorleySeed + 10);
            channels[2] = CalculateWorleyOctaves(point, WorleyCells * 4, WorleySeed + 20);
            channels[3] = channels[2];
        });
    }

    std::vector<float> GenerateCloudWeather(int size)
    {
        constexpr int Period = 8;
        constexpr std::uint32_t Seed = 300;
        constexpr int OctaveCount = 4;

        // 65 thousand texels of 4 octaves, a few milliseconds: one thread is enough.
        const std::size_t side = static_cast<std::size_t>(size);
        std::vector<float> texels(side * side);
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x)
            {
                // A slice through the middle of the 3D noise (z 0.5, between the lattice planes, where it is not 0).
                const glm::vec3 point((static_cast<float>(x) + 0.5f) / static_cast<float>(size),
                                      (static_cast<float>(y) + 0.5f) / static_cast<float>(size), 0.5f);
                float sum = 0.0f;
                float amplitude = 0.5f;
                for (int octave = 0; octave < OctaveCount; ++octave)
                {
                    sum += amplitude * CalculateTiledPerlin(point, Period << octave, Seed + static_cast<std::uint32_t>(octave));
                    amplitude *= 0.5f;
                }

                // About -0.8..0.8 around 0, made 0..1 around 0.5.
                texels[static_cast<std::size_t>(y) * side + static_cast<std::size_t>(x)] =
                    std::clamp(0.5f + sum * 0.6f, 0.0f, 1.0f);
            }
        return texels;
    }
}
