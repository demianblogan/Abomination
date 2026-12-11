#include "Renderer/CloudNoise.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <vector>

namespace Abomination::Renderer
{
    namespace
    {
        // The value of channel at texel (x, y, z) of a texture of size^3 texels of 4 channels.
        float Texel(const std::vector<float>& texels, int size, int x, int y, int z, int channel)
        {
            const std::size_t side = static_cast<std::size_t>(size);
            return texels[((static_cast<std::size_t>(z) * side + static_cast<std::size_t>(y)) * side +
                           static_cast<std::size_t>(x)) *
                              4 +
                          static_cast<std::size_t>(channel)];
        }

        // Whether the texture continues across its edges as smoothly as inside: the step from the last texel to the first
        // (along x, y and z) is no bigger than the biggest step between two neighbours inside.
        void ExpectSeamless(const std::vector<float>& texels, int size)
        {
            for (int channel = 0; channel < 4; ++channel)
            {
                float largestInside = 0.0f;
                float largestAcross = 0.0f;
                // The step between texel (x, y, z) and the next one along axis, wrapping from the last texel to the first.
                const auto step = [&](int x, int y, int z, int axis)
                {
                    const int nextX = axis == 0 ? (x + 1) % size : x;
                    const int nextY = axis == 1 ? (y + 1) % size : y;
                    const int nextZ = axis == 2 ? (z + 1) % size : z;
                    return std::abs(Texel(texels, size, x, y, z, channel) - Texel(texels, size, nextX, nextY, nextZ, channel));
                };
                for (int a = 0; a < size; ++a)
                    for (int b = 0; b < size; ++b)
                    {
                        for (int c = 0; c + 1 < size; ++c)
                            largestInside = std::max({largestInside, step(c, a, b, 0), step(a, c, b, 1), step(a, b, c, 2)});
                        const int last = size - 1;
                        largestAcross =
                            std::max({largestAcross, step(last, a, b, 0), step(a, last, b, 1), step(a, b, last, 2)});
                    }
                EXPECT_LE(largestAcross, largestInside + 1e-5f) << "channel " << channel;
            }
        }
    }

    TEST(CloudNoise, WorleyRepeatsEveryTile)
    {
        const glm::vec3 point(0.13f, 0.71f, 0.42f);
        const float value = CalculateTiledWorley(point, 4, 7);
        EXPECT_NEAR(CalculateTiledWorley(point + glm::vec3(1.0f, 0.0f, 0.0f), 4, 7), value, 1e-5f);
        EXPECT_NEAR(CalculateTiledWorley(point + glm::vec3(0.0f, -1.0f, 0.0f), 4, 7), value, 1e-5f);
        EXPECT_NEAR(CalculateTiledWorley(point + glm::vec3(0.0f, 0.0f, 2.0f), 4, 7), value, 1e-5f);
    }

    TEST(CloudNoise, WorleyStaysBetweenZeroAndOne)
    {
        for (int index = 0; index < 1000; ++index)
        {
            const glm::vec3 point(std::fmod(index * 0.6180339f, 1.0f), std::fmod(index * 0.4142136f, 1.0f),
                                  std::fmod(index * 0.7320508f, 1.0f));
            const float value = CalculateTiledWorley(point, 5, 3);
            EXPECT_GE(value, 0.0f);
            EXPECT_LE(value, 1.0f);
        }
    }

    TEST(CloudNoise, PerlinIsZeroAtTheLatticeAndRepeatsEveryTile)
    {
        // A corner of the lattice: 4 cells over the tile, so every quarter.
        EXPECT_NEAR(CalculateTiledPerlin(glm::vec3(0.25f, 0.5f, 0.75f), 4, 1), 0.0f, 1e-5f);

        const glm::vec3 point(0.37f, 0.11f, 0.83f);
        const float value = CalculateTiledPerlin(point, 4, 1);
        EXPECT_NE(value, 0.0f);
        EXPECT_NEAR(CalculateTiledPerlin(point + glm::vec3(1.0f, 1.0f, -1.0f), 4, 1), value, 1e-5f);
    }

    TEST(CloudNoise, DifferentSeedsGiveDifferentNoise)
    {
        const glm::vec3 point(0.37f, 0.11f, 0.83f);
        EXPECT_NE(CalculateTiledWorley(point, 4, 1), CalculateTiledWorley(point, 4, 2));
        EXPECT_NE(CalculateTiledPerlin(point, 4, 1), CalculateTiledPerlin(point, 4, 2));
    }

    TEST(CloudNoise, ShapeTextureIsSeamlessAndInRange)
    {
        constexpr int Size = 16;
        const std::vector<float> shape = GenerateCloudShapeNoise(Size);
        ASSERT_EQ(shape.size(), static_cast<std::size_t>(Size * Size * Size * 4));
        EXPECT_TRUE(std::ranges::all_of(shape, [](float value) { return value >= 0.0f && value <= 1.0f; }));
        ExpectSeamless(shape, Size);
    }

    TEST(CloudNoise, DetailTextureIsSeamlessAndInRange)
    {
        constexpr int Size = 16;
        const std::vector<float> detail = GenerateCloudDetailNoise(Size);
        ASSERT_EQ(detail.size(), static_cast<std::size_t>(Size * Size * Size * 4));
        EXPECT_TRUE(std::ranges::all_of(detail, [](float value) { return value >= 0.0f && value <= 1.0f; }));
        ExpectSeamless(detail, Size);
    }

    TEST(CloudNoise, WeatherMapIsSeamlessAndInRangeAndVaries)
    {
        constexpr int Size = 64;
        const std::vector<float> weather = GenerateCloudWeather(Size);
        ASSERT_EQ(weather.size(), static_cast<std::size_t>(Size * Size));
        EXPECT_TRUE(std::ranges::all_of(weather, [](float value) { return value >= 0.0f && value <= 1.0f; }));

        // Covered and clear areas, not one gray.
        const auto [lowest, highest] = std::ranges::minmax(weather);
        EXPECT_GT(highest - lowest, 0.3f);

        // The last column goes on into the first, the last row into the first: neighbours differ little across the seam,
        // as much as anywhere inside.
        for (int index = 0; index < Size; ++index)
        {
            EXPECT_NEAR(weather[static_cast<std::size_t>(index * Size + Size - 1)],
                        weather[static_cast<std::size_t>(index * Size)], 0.15f);
            EXPECT_NEAR(weather[static_cast<std::size_t>((Size - 1) * Size + index)],
                        weather[static_cast<std::size_t>(index)], 0.15f);
        }
    }

    // How long the textures of the game take (run in Release with --gtest_also_run_disabled_tests): they are made when it
    // starts.
    TEST(CloudNoise, DISABLED_BenchmarkGameTextures)
    {
        const auto start = std::chrono::steady_clock::now();
        const std::vector<float> shape = GenerateCloudShapeNoise(CloudShapeTextureSize);
        const auto middle = std::chrono::steady_clock::now();
        const std::vector<float> detail = GenerateCloudDetailNoise(CloudDetailTextureSize);
        const auto end = std::chrono::steady_clock::now();
        std::printf("Shape: %.0f ms, detail: %.0f ms\n",
                    std::chrono::duration<double, std::milli>(middle - start).count(),
                    std::chrono::duration<double, std::milli>(end - middle).count());
        EXPECT_FALSE(shape.empty() || detail.empty());
    }
}
