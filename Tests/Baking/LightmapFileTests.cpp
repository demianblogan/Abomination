#include "Baking/LightmapFile.h"
#include "Baking/LightmapBaker.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace Abomination::Baking
{
    namespace
    {
        // An atlas of two floors, and every luxel of their rectangles given a different light.
        World::LightmapAtlas MakeAtlas()
        {
            const std::vector<World::LightmapFaceSource> faces = {
                World::LightmapFaceSource{.polygon = {{0.0, 0.0, 0.0}, {64.0, 0.0, 0.0}, {64.0, 32.0, 0.0}, {0.0, 32.0, 0.0}}},
                World::LightmapFaceSource{.polygon = {{0.0, 0.0, 8.0}, {16.0, 0.0, 8.0}, {16.0, 16.0, 8.0}, {0.0, 16.0, 8.0}}},
            };
            return World::BuildLightmapAtlas(faces);
        }

        // Every luxel of the faces a different number, counting from first.
        std::vector<std::uint32_t> MakeTexels(const World::LightmapAtlas& atlas, std::uint32_t first = 1)
        {
            const std::size_t size = World::LightmapAtlasSize;
            std::vector<std::uint32_t> texels(size * size, 0);
            std::uint32_t value = first;
            for (const World::LightmapFace& face : atlas.faces)
                for (int y = 0; y < face.size.y; ++y)
                    for (int x = 0; x < face.size.x; ++x)
                        texels[static_cast<std::size_t>(face.position.y + y) * World::LightmapAtlasSize + face.position.x +
                               x] = value++;
            return texels;
        }

        std::filesystem::path GetTemporaryPath()
        {
            return std::filesystem::temp_directory_path() / "AbominationLightmapFileTest.lightmap";
        }
    }

    TEST(LightmapFile, RGB9E5KeepsLightToAboutThreeDigits)
    {
        for (const glm::vec3 color : {glm::vec3(0.0f), glm::vec3(1.0f), glm::vec3(0.02f, 0.5f, 3.0f),
                                      glm::vec3(120.0f, 40.0f, 2.0f), glm::vec3(1e-4f, 2e-4f, 0.0f)})
        {
            const glm::vec3 unpacked = UnpackRGB9E5(PackRGB9E5(color));
            // The largest channel sets the step for all three: 1/512 of it, rounded to half a step.
            const float step = std::max({color.r, color.g, color.b}) / 256.0f;
            EXPECT_NEAR(unpacked.r, color.r, step);
            EXPECT_NEAR(unpacked.g, color.g, step);
            EXPECT_NEAR(unpacked.b, color.b, step);
        }
    }

    TEST(LightmapFile, RGB9E5TurnsNegativeIntoBlackAndClampsHuge)
    {
        EXPECT_EQ(UnpackRGB9E5(PackRGB9E5(glm::vec3(-1.0f))), glm::vec3(0.0f));
        EXPECT_NEAR(UnpackRGB9E5(PackRGB9E5(glm::vec3(1e9f))).r, 65408.0f, 1.0f);
    }

    TEST(LightmapFile, FacesArePackedIntoTheirRectangles)
    {
        const World::LightmapAtlas atlas = MakeAtlas();
        BakedLightmap faces;
        for (const World::LightmapFace& face : atlas.faces)
            faces.emplace_back(static_cast<std::size_t>(face.size.x) * face.size.y,
                               glm::vec3(static_cast<float>(faces.size() + 1)));

        const std::vector<std::uint32_t> texels = PackLightmap(atlas, faces);
        const World::LightmapFace& second = atlas.faces[1];
        const std::size_t corner = static_cast<std::size_t>(second.position.y) * World::LightmapAtlasSize + second.position.x;
        EXPECT_EQ(UnpackRGB9E5(texels[corner]), glm::vec3(2.0f));
    }

    TEST(LightmapFile, FireLightKeepsDimLightFinerThanBright)
    {
        // A channel holds the square root of light / 16 in 255 steps: around light l a step is about
        // 2 * sqrt(l * 16) / 255, so 0.04 (a fire 5 m away) keeps about 5% and 9 (30 cm) about 1.3%.
        const glm::vec4 light(0.04f, 1.0f, 9.0f, 0.0f);
        const glm::vec4 unpacked = UnpackFireLight(PackFireLight(light));
        for (int channel = 0; channel < 3; ++channel)
        {
            const float step = 2.0f * std::sqrt(light[channel] * LargestFireLight) / 255.0f;
            EXPECT_NEAR(unpacked[channel], light[channel], step * 0.5f + 1e-6f);
        }
        EXPECT_EQ(unpacked.w, 0.0f);

        // Above the largest light and below 0 it is held at the ends.
        EXPECT_EQ(UnpackFireLight(PackFireLight(glm::vec4(100.0f, -1.0f, 0.0f, 0.0f))),
                  glm::vec4(LargestFireLight, 0.0f, 0.0f, 0.0f));
    }

    TEST(LightmapFile, FireLightOfAFaceIsPackedIntoItsRectangle)
    {
        const World::LightmapAtlas atlas = MakeAtlas();
        BakedFires fires;
        for (const World::LightmapFace& face : atlas.faces)
            fires.emplace_back(static_cast<std::size_t>(face.size.x) * face.size.y,
                               glm::vec4(static_cast<float>(fires.size() + 1), 0.0f, 0.0f, 16.0f));

        const std::vector<std::uint32_t> texels = PackFireLightmap(atlas, fires);
        const World::LightmapFace& second = atlas.faces[1];
        const std::size_t corner = static_cast<std::size_t>(second.position.y) * World::LightmapAtlasSize + second.position.x;
        EXPECT_EQ(texels[corner], PackFireLight(glm::vec4(2.0f, 0.0f, 0.0f, 16.0f)));
    }

    TEST(LightmapFile, SavedLightmapIsLoadedBack)
    {
        const World::LightmapAtlas atlas = MakeAtlas();
        const std::vector<std::uint32_t> texels = MakeTexels(atlas);
        const std::filesystem::path path = GetTemporaryPath();

        LightProbeGrid probes{.origin = {1.0f, 2.0f, 3.0f}, .spacing = 0.5f, .size = {2, 1, 1}};
        probes.probes = {LightProbe{.red = {1.0f, 2.0f, 3.0f, 4.0f}, .sunVisibility = 1.0f},
                         LightProbe{.blue = {0.5f, 0.0f, 0.0f, -0.5f}}};

        LightProbeGrid coarseProbes{.origin = {-8.0f, 0.0f, -8.0f}, .spacing = 4.0f, .size = {1, 1, 1}};
        coarseProbes.probes = {LightProbe{.green = {0.25f, 0.0f, 0.0f, 0.0f}, .sunVisibility = 0.5f}};

        const std::vector<std::uint32_t> fireTexels = MakeTexels(atlas, 100000);
        ASSERT_TRUE(SaveLightmap(path, atlas, texels, probes, coarseProbes, fireTexels, 42).has_value());
        const std::optional<LoadedLightmap> loaded = LoadLightmap(path, atlas, 42);
        std::filesystem::remove(path);

        ASSERT_TRUE(loaded.has_value());
        EXPECT_EQ(loaded->texels, texels);
        EXPECT_EQ(loaded->fireTexels, fireTexels);
        EXPECT_EQ(loaded->probes.origin, probes.origin);
        EXPECT_EQ(loaded->probes.spacing, probes.spacing);
        EXPECT_EQ(loaded->probes.size, probes.size);
        ASSERT_EQ(loaded->probes.probes.size(), 2u);
        EXPECT_EQ(loaded->probes.probes[0].red, probes.probes[0].red);
        EXPECT_EQ(loaded->probes.probes[0].sunVisibility, 1.0f);
        EXPECT_EQ(loaded->probes.probes[1].blue, probes.probes[1].blue);
        EXPECT_EQ(loaded->coarseProbes.origin, coarseProbes.origin);
        EXPECT_EQ(loaded->coarseProbes.spacing, 4.0f);
        ASSERT_EQ(loaded->coarseProbes.probes.size(), 1u);
        EXPECT_EQ(loaded->coarseProbes.probes[0].green, coarseProbes.probes[0].green);
    }

    TEST(LightmapFile, LightmapOfAnotherMapIsNotLoaded)
    {
        const World::LightmapAtlas atlas = MakeAtlas();
        const std::filesystem::path path = GetTemporaryPath();

        ASSERT_TRUE(SaveLightmap(path, atlas, MakeTexels(atlas), LightProbeGrid{}, LightProbeGrid{}, MakeTexels(atlas), 42)
                        .has_value());
        const std::optional<LoadedLightmap> loaded = LoadLightmap(path, atlas, 43);
        std::filesystem::remove(path);

        EXPECT_FALSE(loaded.has_value());
    }

    TEST(LightmapFile, SignatureChangesWithAnyByteOfTheMap)
    {
        std::vector<std::byte> bytes(100, std::byte{7});
        const std::uint64_t before = CalculateLightmapSignature(bytes, Renderer::Sun{});
        bytes[50] = std::byte{8};
        EXPECT_NE(CalculateLightmapSignature(bytes, Renderer::Sun{}), before);
    }

    TEST(LightmapFile, SignatureIgnoresLineEnds)
    {
        const std::string lf = "{\n\"classname\" \"worldspawn\"\n}\n";
        const std::string crlf = "{\r\n\"classname\" \"worldspawn\"\r\n}\r\n";
        EXPECT_EQ(CalculateLightmapSignature(std::as_bytes(std::span(lf)), Renderer::Sun{}),
                  CalculateLightmapSignature(std::as_bytes(std::span(crlf)), Renderer::Sun{}));
    }

    TEST(LightmapFile, SignatureIgnoresThingsToPickUp)
    {
        const auto sign = [](const std::string& map)
        { return CalculateLightmapSignature(std::as_bytes(std::span(map)), Renderer::Sun{}); };
        const std::string level = "// entity 0\n{\n\"classname\" \"worldspawn\"\n}\n";
        const std::string shells = "// entity 1\n{\n\"classname\" \"pickup_shells\"\n\"origin\" \"1 2 3\"\n}\n";
        const std::string letter = "{\r\n\"origin\" \"4 5 6\"\r\n\"classname\" \"pickup_letter\"\r\n}\r\n";
        const std::string torch = "// entity 1\n{\n\"classname\" \"torch\"\n\"origin\" \"1 2 3\"\n}\n";

        EXPECT_EQ(sign(level + shells), sign(level));
        EXPECT_EQ(sign(level + shells + letter), sign(level));
        EXPECT_EQ(sign(level + shells + torch), sign(level + torch));
        EXPECT_NE(sign(level + torch), sign(level));
    }

    TEST(LightmapFile, SignatureChangesWithTheSun)
    {
        const std::vector<std::byte> bytes(100, std::byte{7});
        Renderer::Sun lower;
        lower.towardsSun = glm::vec3(0.0f, 0.5f, 0.866f);
        EXPECT_NE(CalculateLightmapSignature(bytes, lower), CalculateLightmapSignature(bytes, Renderer::Sun{}));
    }

    TEST(LightmapFile, LightmapLiesNextToItsMap)
    {
        EXPECT_EQ(GetLightmapPath("Maps/Chapel.map"), std::filesystem::path("Maps/Chapel.lightmap"));
    }
}
