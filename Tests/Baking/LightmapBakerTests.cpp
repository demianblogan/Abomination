#include "Baking/LightmapBaker.h"
#include "World/LevelMesh.h"
#include "World/LightSources.h"
#include "World/MapLights.h"
#include "World/MapParser.h"

#include <glm/exponential.hpp>
#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <string>
#include <cmath>
#include <vector>

namespace Abomination::Baking
{
    namespace
    {
        // A level square of width x depth map units at height z, facing up (or down: then its corners go the other way,
        // counter-clockwise seen from below).
        World::LightmapFaceSource Square(double x, double y, double width, double depth, double z, bool facingUp = true)
        {
            Core::ConvexPolygon polygon = {{x, y, z}, {x + width, y, z}, {x + width, y + depth, z}, {x, y + depth, z}};
            if (!facingUp)
                std::ranges::reverse(polygon);
            return World::LightmapFaceSource{
                .polygon = polygon,
                .normal = {0.0, 0.0, facingUp ? 1.0 : -1.0},
                .textureName = "Stone",
            };
        }

        // The baked light of the luxel (s, t) of face number index (past its border).
        glm::vec3 ReadLuxel(const BakedLightmap& baked, const BakeScene& scene, std::size_t index, int s, int t)
        {
            const World::LightmapFace& face = scene.atlas.faces[index];
            const int x = World::LightmapBorder + s, y = World::LightmapBorder + t;
            return baked[index][static_cast<std::size_t>(y) * face.size.x + x];
        }

        // The light of the fires of the luxel (s, t) of face number index (past its border).
        glm::vec4 ReadFireLuxel(const BakedFires& fires, const BakeScene& scene, std::size_t index, int s, int t)
        {
            const World::LightmapFace& face = scene.atlas.faces[index];
            const int x = World::LightmapBorder + s, y = World::LightmapBorder + t;
            return fires[index][static_cast<std::size_t>(y) * face.size.x + x];
        }

        // A scene without the sun.
        BakeScene MakeScene(const std::vector<World::LightmapFaceSource>& faces)
        {
            BakeScene scene;
            scene.atlas = World::BuildLightmapAtlas(faces);
            scene.sun.intensity = 0.0f;
            return scene;
        }
    }

    TEST(LightmapBaker, LightFallsOnTheFloorAsTheShaderComputesIt)
    {
        // A floor of 4 x 4 m and a light 2 m above its middle (map (64, 64, 64) is game (2, 2, -2)).
        BakeScene scene = MakeScene({Square(0.0, 0.0, 128.0, 128.0, 0.0)});
        BakeLight lamp{.position = {2.0f, 2.0f, -2.0f}};
        lamp.light.intensity = 5.0f;
        lamp.light.range = 10.0f;
        lamp.light.radius = 0.01f;
        scene.lights.push_back(lamp);

        std::atomic<int> facesDone = 0;
        const BakedLightmap baked = BakeDirectLight(scene, BakeSettings{}, facesDone);
        EXPECT_EQ(facesDone, 1);

        // The luxel (4, 4) is at map (16, 16, 0), game (0.5, 0, -0.5): 1.5, 2 and 1.5 m from the light, so 8.5 m squared.
        // Its points spread over 4 units around it, so the average differs a little from the light at its middle.
        const float distanceSquared = 8.5f;
        const float window = 1.0f - (distanceSquared / 100.0f) * (distanceSquared / 100.0f);
        const float facing = 2.0f / std::sqrt(distanceSquared);
        const float expected = 5.0f * window * window / distanceSquared * facing;
        EXPECT_NEAR(ReadLuxel(baked, scene, 0, 4, 4).x, expected, expected * 0.02f);
    }

    TEST(LightmapBaker, BlockerCastsAShadow)
    {
        // The floor, the light 2 m above its middle, and a plate of 1 x 1 m between them, 1 m above the floor.
        BakeScene scene = MakeScene({Square(0.0, 0.0, 128.0, 128.0, 0.0), Square(48.0, 48.0, 32.0, 32.0, 32.0, false)});
        BakeLight lamp{.position = {2.0f, 2.0f, -2.0f}};
        lamp.light.radius = 0.01f;
        scene.lights.push_back(lamp);

        std::atomic<int> facesDone = 0;
        const BakedLightmap baked = BakeDirectLight(scene, BakeSettings{}, facesDone);

        // Under the middle of the plate (luxel 16, 16 is map (64, 64)) is dark; near the corner of the floor is lit.
        EXPECT_FLOAT_EQ(ReadLuxel(baked, scene, 0, 16, 16).x, 0.0f);
        EXPECT_GT(ReadLuxel(baked, scene, 0, 4, 4).x, 0.1f);
    }

    TEST(LightmapBaker, LightOfAFireIsBakedApartWithItsShadow)
    {
        // The floor, an orange fire 2 m above its middle, and a plate of 1 x 1 m between them, 1 m above the floor, facing
        // down (away from the fire).
        BakeScene scene = MakeScene({Square(0.0, 0.0, 128.0, 128.0, 0.0), Square(48.0, 48.0, 32.0, 32.0, 32.0, false)});
        BakeLight fire{.position = {2.0f, 2.0f, -2.0f}, .fire = 0};
        fire.light.color = {1.0f, 0.5f, 0.2f};
        fire.light.intensity = 5.0f;
        fire.light.radius = 0.01f;
        scene.lights.push_back(fire);

        // The floor gets the fire in its first place; the plate faces away from it and gets none.
        const std::vector<World::FireSource> levelFires = {World::FireSource{.position = fire.position, .light = fire.light}};
        World::ChooseFaceFires(scene.atlas, levelFires);
        const std::array<int, World::MaximumFiresPerFace> floorFires{0, World::NoFire, World::NoFire, World::NoFire};
        EXPECT_EQ(scene.atlas.faces[0].fires, floorFires);
        EXPECT_EQ(scene.atlas.faces[1].fires[0], World::NoFire);

        std::atomic<int> facesDone = 0;
        BakedFires fires;
        const BakedLightmap baked = BakeDirectLight(scene, BakeSettings{}, facesDone, {}, &fires);
        ASSERT_EQ(fires.size(), 2u);

        // Where the floor is lit, its light is the light of the fire times its color and intensity: the fire is the only
        // light. Under the plate both are 0.
        const auto fireLight = [&](int s, int t) { return ReadFireLuxel(fires, scene, 0, s, t).x; };
        const glm::vec3 lit = ReadLuxel(baked, scene, 0, 4, 4);
        EXPECT_GT(fireLight(4, 4), 0.05f);
        EXPECT_NEAR(lit.r, 5.0f * fireLight(4, 4), 1e-5f);
        EXPECT_NEAR(lit.g, 2.5f * fireLight(4, 4), 1e-5f);
        EXPECT_FLOAT_EQ(fireLight(16, 16), 0.0f);
    }

    TEST(LightmapBaker, OnlyTheFiresOfAFaceAreBakedApart)
    {
        // The floor, two fires above it and a lamp. The floor is given only fire 1, in its first place.
        BakeScene scene = MakeScene({Square(0.0, 0.0, 128.0, 128.0, 0.0)});
        scene.lights.push_back(BakeLight{.position = {1.0f, 2.0f, -1.0f}, .fire = 0});
        scene.lights.push_back(BakeLight{.position = {3.0f, 2.0f, -3.0f}, .fire = 1});
        scene.lights.push_back(BakeLight{.position = {2.0f, 2.0f, -2.0f}});
        for (BakeLight& lamp : scene.lights)
            lamp.light.radius = 0.01f;
        scene.atlas.faces[0].fires = {1, World::NoFire, World::NoFire, World::NoFire};

        std::atomic<int> facesDone = 0;
        BakedFires fires;
        const BakedLightmap baked = BakeDirectLight(scene, BakeSettings{}, facesDone, {}, &fires);

        // Its first channel has the light of fire 1 (white, intensity 1: a fifth of its light of 5), the others nothing;
        // the luxel gets far more, from all three.
        const glm::vec4 fireLight = ReadFireLuxel(fires, scene, 0, 24, 24);
        EXPECT_GT(fireLight.x, 0.05f);
        EXPECT_EQ(glm::vec3(fireLight.y, fireLight.z, fireLight.w), glm::vec3(0.0f));
        EXPECT_GT(ReadLuxel(baked, scene, 0, 24, 24).x, 5.0f * fireLight.x * 1.5f);
    }

    TEST(LightmapBaker, SunShinesThroughTheSkyButNotThroughARoof)
    {
        // The floor; above it at 2 m a roof over its half x < 64 and the sky over the other half. The sun is straight up.
        BakeScene scene = MakeScene({Square(0.0, 0.0, 128.0, 128.0, 0.0), Square(0.0, 0.0, 64.0, 128.0, 64.0, false)});
        scene.skyPolygons.push_back(Square(64.0, 0.0, 64.0, 128.0, 64.0, false).polygon);
        scene.sun = Renderer::Sun{.towardsSun = {0.0f, 1.0f, 0.0f}, .color = glm::vec3(1.0f), .intensity = 3.0f};

        std::atomic<int> facesDone = 0;
        const BakedLightmap baked = BakeDirectLight(scene, BakeSettings{}, facesDone);

        // Under the sky (map x 96) the floor gets the whole sun; under the roof (map x 32), nothing.
        EXPECT_NEAR(ReadLuxel(baked, scene, 0, 24, 16).x, 3.0f, 0.01f);
        EXPECT_FLOAT_EQ(ReadLuxel(baked, scene, 0, 8, 16).x, 0.0f);
    }

    TEST(LightmapBaker, SunThroughStainedGlassTakesItsColor)
    {
        // The floor; above it at 2 m a pane of green glass over its half x < 64 (a thin box: its underside and its top),
        // the sky over the whole floor above it. The sun is straight up.
        BakeScene scene = MakeScene({Square(0.0, 0.0, 128.0, 128.0, 0.0), Square(0.0, 0.0, 64.0, 128.0, 64.0, false),
                                     Square(0.0, 0.0, 64.0, 128.0, 68.0)});
        scene.skyPolygons.push_back(Square(-500.0, -500.0, 1128.0, 1128.0, 200.0, false).polygon);
        scene.sun = Renderer::Sun{.towardsSun = {0.0f, 1.0f, 0.0f}, .color = glm::vec3(1.0f), .intensity = 3.0f};

        // The pane lets through a quarter of the red and the blue and all of the green: each of its two faces the square
        // root of that.
        const glm::vec3 paneColor(0.25f, 1.0f, 0.25f);
        scene.faceTransmittances = {glm::vec3(0.0f), glm::sqrt(paneColor), glm::sqrt(paneColor)};

        std::atomic<int> facesDone = 0;
        const BakedLightmap baked = BakeDirectLight(scene, BakeSettings{}, facesDone);

        // Beside the pane (map x 96) the floor gets the whole white sun; under it (map x 32), the sun in its color.
        const glm::vec3 open = ReadLuxel(baked, scene, 0, 24, 16);
        const glm::vec3 underGlass = ReadLuxel(baked, scene, 0, 8, 16);
        EXPECT_NEAR(open.r, 3.0f, 0.01f);
        EXPECT_NEAR(open.g, 3.0f, 0.01f);
        EXPECT_NEAR(underGlass.r, 0.75f, 0.01f);
        EXPECT_NEAR(underGlass.g, 3.0f, 0.01f);
        EXPECT_NEAR(underGlass.b, 0.75f, 0.01f);
    }

    TEST(LightmapBaker, BarsThinnerThanALuxelGiveAnEvenHalfShade)
    {
        // The floor and, 2 m above it, bars 1 unit wide every 4 units (a quarter of every luxel, each inside one luxel:
        // a luxel covers 2 units around its middle), the sun straight up.
        std::vector<World::LightmapFaceSource> faces = {Square(0.0, 0.0, 128.0, 128.0, 0.0)};
        for (double x = 0.5; x < 128.0; x += 4.0)
            faces.push_back(Square(x, 0.0, 1.0, 128.0, 64.0, false));
        BakeScene scene = MakeScene(faces);
        scene.sun = Renderer::Sun{.towardsSun = {0.0f, 1.0f, 0.0f}, .color = glm::vec3(1.0f), .intensity = 3.0f};

        std::atomic<int> facesDone = 0;
        const BakedLightmap baked = BakeDirectLight(scene, BakeSettings{.sunAngle = 0.0f}, facesDone);

        // The points of every luxel are spread over all of it, so every luxel sees the bars cover a quarter of it: three
        // quarters of the sun everywhere (give or take a point of 16 on the edge of a bar), not lit and dark luxels by turns.
        for (int t = 4; t < 28; ++t)
            for (int s = 4; s < 28; ++s)
                EXPECT_NEAR(ReadLuxel(baked, scene, 0, s, t).x, 3.0f * 0.75f, 0.3f) << s << ", " << t;
    }

    TEST(LightmapBaker, BorderCopiesTheEdgeOfTheFace)
    {
        BakeScene scene = MakeScene({Square(0.0, 0.0, 64.0, 64.0, 0.0)});
        scene.sun = Renderer::Sun{.towardsSun = glm::normalize(glm::vec3(1.0f, 1.0f, 0.0f)), .intensity = 3.0f};

        std::atomic<int> facesDone = 0;
        const BakedLightmap baked = BakeDirectLight(scene, BakeSettings{}, facesDone);

        // The luxel left of the grid (s = -1) and the one below it (t = -1) copy their neighbors of the grid.
        EXPECT_EQ(ReadLuxel(baked, scene, 0, -1, 3), ReadLuxel(baked, scene, 0, 0, 3));
        EXPECT_EQ(ReadLuxel(baked, scene, 0, 3, -1), ReadLuxel(baked, scene, 0, 3, 0));
        EXPECT_GT(ReadLuxel(baked, scene, 0, 0, 3).x, 0.0f);
    }

    TEST(LightmapBaker, OpenFloorGetsTheWholeSky)
    {
        BakeScene scene = MakeScene({Square(0.0, 0.0, 128.0, 128.0, 0.0)});
        scene.sun.skyColor = glm::vec3(1.0f);
        scene.sun.skyIntensity = 1.0f;

        std::atomic<int> facesDone = 0;
        const BakedLightmap baked = BakeLightmap(scene, BakeSettings{}, facesDone);

        // Every ray from the floor reaches the open sky; every pass counted the face.
        EXPECT_EQ(facesDone, CountBakePasses(BakeSettings{}));
        EXPECT_NEAR(ReadLuxel(baked, scene, 0, 16, 16).x, 1.0f, 1e-4f);
    }

    TEST(LightmapBaker, FloorUnderAWideRoofSeesAlmostNoSky)
    {
        // A roof 2 m above the floor reaching 15 m beyond it on every side: only rays almost along the floor get out.
        BakeScene scene =
            MakeScene({Square(0.0, 0.0, 128.0, 128.0, 0.0), Square(-500.0, -500.0, 1128.0, 1128.0, 64.0, false)});
        scene.sun.skyColor = glm::vec3(1.0f);
        scene.sun.skyIntensity = 1.0f;

        std::atomic<int> facesDone = 0;
        const BakedLightmap baked = BakeLightmap(scene, BakeSettings{}, facesDone);

        EXPECT_LT(ReadLuxel(baked, scene, 0, 16, 16).x, 0.05f);
    }

    TEST(LightmapBaker, SunOnTheFloorLightsAWallBesideIt)
    {
        // The floor in the sun (straight up) and a wall standing on it at map x 64, facing -X: the sun only grazes the wall,
        // so its light is the light the floor reflects (half of it, the albedo of a face without a texture).
        const World::LightmapFaceSource wall{
            .polygon = {{64.0, 128.0, 0.0}, {64.0, 0.0, 0.0}, {64.0, 0.0, 64.0}, {64.0, 128.0, 64.0}},
            .normal = {-1.0, 0.0, 0.0},
        };
        BakeScene scene = MakeScene({Square(0.0, 0.0, 128.0, 128.0, 0.0), wall});
        scene.sun = Renderer::Sun{.towardsSun = {0.0f, 1.0f, 0.0f}, .intensity = 3.0f, .skyIntensity = 0.0f};

        std::atomic<int> facesDone = 0;
        const BakedLightmap direct = BakeDirectLight(scene, BakeSettings{}, facesDone);
        const BakedLightmap baked = BakeLightmap(scene, BakeSettings{}, facesDone);

        // The middle of the wall: no direct light, and about half of what it sees is the lit floor (3 x 0.5 albedo).
        EXPECT_NEAR(ReadLuxel(direct, scene, 1, 16, 8).x, 0.0f, 1e-4f);
        EXPECT_GT(ReadLuxel(baked, scene, 1, 16, 8).x, 0.3f);
        EXPECT_LT(ReadLuxel(baked, scene, 1, 16, 8).x, 1.5f);
    }

    TEST(LightmapBaker, SkyLightIsReflectedAgainByLaterBounces)
    {
        // No sun, only the sky: the wall gets it straight from the half of the sky it sees, and the second bounce adds the
        // sky light that fell on the floor and is reflected up onto the wall.
        const World::LightmapFaceSource wall{
            .polygon = {{64.0, 128.0, 0.0}, {64.0, 0.0, 0.0}, {64.0, 0.0, 64.0}, {64.0, 128.0, 64.0}},
            .normal = {-1.0, 0.0, 0.0},
        };
        BakeScene scene = MakeScene({Square(0.0, 0.0, 128.0, 128.0, 0.0), wall});
        scene.sun = Renderer::Sun{.intensity = 0.0f, .skyColor = glm::vec3(1.0f), .skyIntensity = 1.0f};

        std::atomic<int> facesDone = 0;
        const BakedLightmap oneBounce = BakeLightmap(scene, BakeSettings{.bounceCount = 1}, facesDone);
        facesDone = 0;
        const BakedLightmap threeBounces = BakeLightmap(scene, BakeSettings{.bounceCount = 3}, facesDone);

        EXPECT_EQ(facesDone, 2 * 4);
        EXPECT_GT(ReadLuxel(threeBounces, scene, 1, 16, 8).x, ReadLuxel(oneBounce, scene, 1, 16, 8).x + 0.05f);
    }

    TEST(LightmapBaker, ProbeAboveAnOpenFloorSeesTheSkyAndTheFloor)
    {
        // One probe half a meter above the middle of a floor of 4 x 4 m under the open sky.
        BakeScene scene = MakeScene({Square(0.0, 0.0, 128.0, 128.0, 0.0)});
        scene.sun.skyColor = glm::vec3(1.0f);
        scene.sun.skyIntensity = 1.0f;
        std::atomic<int> facesDone = 0;
        const BakedLightmap baked = BakeLightmap(scene, BakeSettings{}, facesDone);

        LightProbeGrid grid{.origin = {2.0f, 0.5f, -2.0f}, .spacing = 1.0f, .size = {1, 1, 1}};
        grid.probes.resize(1);
        BakeLightProbes(scene, BakeSettings{}, baked, grid);

        // A surface facing up gets the whole sky, as the floor does; one facing down the light of the floor, which
        // reflects half of the sky (the albedo of a face without a texture), less what passes beside the floor.
        const LightProbe& probe = grid.probes[0];
        EXPECT_NEAR(CalculateProbeLight(probe, glm::vec3(0.0f, 1.0f, 0.0f)).x, 1.0f, 0.1f);
        const float fromBelow = CalculateProbeLight(probe, glm::vec3(0.0f, -1.0f, 0.0f)).x;
        EXPECT_GT(fromBelow, 0.25f);
        EXPECT_LT(fromBelow, 0.55f);
        EXPECT_EQ(probe.sunVisibility, 1.0f);
    }

    TEST(LightmapBaker, ProbeUnderARoofDoesNotSeeTheSun)
    {
        // A roof 2 m up (its underside and its top), much wider than the floor, and the sun straight overhead: a probe
        // under the roof and one above it.
        BakeScene scene = MakeScene({Square(0.0, 0.0, 128.0, 128.0, 0.0), Square(-500.0, -500.0, 1128.0, 1128.0, 64.0, false),
                                     Square(-500.0, -500.0, 1128.0, 1128.0, 68.0)});
        scene.sun = Renderer::Sun{.towardsSun = {0.0f, 1.0f, 0.0f}, .intensity = 3.0f};
        std::atomic<int> facesDone = 0;
        const BakedLightmap baked = BakeLightmap(scene, BakeSettings{}, facesDone);

        LightProbeGrid grid{.origin = {2.0f, 1.0f, -2.0f}, .spacing = 2.0f, .size = {1, 2, 1}};
        grid.probes.resize(2);
        BakeLightProbes(scene, BakeSettings{}, baked, grid);

        EXPECT_EQ(grid.probes[0].sunVisibility, 0.0f);
        EXPECT_EQ(grid.probes[1].sunVisibility, 1.0f);
    }

    TEST(LightmapBaker, ProbeUnderGlassSeesThePartOfTheSunItLetsThrough)
    {
        // The roof above of the test before, made of glass that lets through half of every color (each of its two faces
        // the square root of that).
        BakeScene scene = MakeScene({Square(0.0, 0.0, 128.0, 128.0, 0.0), Square(-500.0, -500.0, 1128.0, 1128.0, 64.0, false),
                                     Square(-500.0, -500.0, 1128.0, 1128.0, 68.0)});
        scene.sun = Renderer::Sun{.towardsSun = {0.0f, 1.0f, 0.0f}, .intensity = 3.0f};
        scene.faceTransmittances = {glm::vec3(0.0f), glm::vec3(std::sqrt(0.5f)), glm::vec3(std::sqrt(0.5f))};
        std::atomic<int> facesDone = 0;
        const BakedLightmap baked = BakeLightmap(scene, BakeSettings{}, facesDone);

        LightProbeGrid grid{.origin = {2.0f, 1.0f, -2.0f}, .spacing = 2.0f, .size = {1, 1, 1}};
        grid.probes.resize(1);
        BakeLightProbes(scene, BakeSettings{}, baked, grid);

        EXPECT_NEAR(grid.probes[0].sunVisibility, 0.5f, 0.001f);
    }

    TEST(LightmapBaker, ProbeInsideAWallTakesTheLightOfItsNeighbors)
    {
        // A closed box of 2 x 2 x 2 m (its faces facing out) on nothing, under the sky, and three probes in a row: left of
        // it, inside it, right of it. The one inside sees only the backs of the faces.
        const auto face = [](Core::ConvexPolygon polygon, glm::dvec3 normal)
        {
            return World::LightmapFaceSource{.polygon = std::move(polygon), .normal = normal, .textureName = "Stone"};
        };
        BakeScene scene = MakeScene({
            Square(0.0, 0.0, 64.0, 64.0, 0.0, false),
            Square(0.0, 0.0, 64.0, 64.0, 64.0),
            face({{0.0, 64.0, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 64.0}, {0.0, 64.0, 64.0}}, {-1.0, 0.0, 0.0}),
            face({{64.0, 0.0, 0.0}, {64.0, 64.0, 0.0}, {64.0, 64.0, 64.0}, {64.0, 0.0, 64.0}}, {1.0, 0.0, 0.0}),
            face({{0.0, 0.0, 0.0}, {64.0, 0.0, 0.0}, {64.0, 0.0, 64.0}, {0.0, 0.0, 64.0}}, {0.0, -1.0, 0.0}),
            face({{64.0, 64.0, 0.0}, {0.0, 64.0, 0.0}, {0.0, 64.0, 64.0}, {64.0, 64.0, 64.0}}, {0.0, 1.0, 0.0}),
        });
        scene.sun.skyColor = glm::vec3(1.0f);
        scene.sun.skyIntensity = 1.0f;
        std::atomic<int> facesDone = 0;
        const BakedLightmap baked = BakeLightmap(scene, BakeSettings{}, facesDone);

        // The middle of the box, map (32, 32, 32), is game (1, 1, -1).
        LightProbeGrid grid{.origin = {-1.0f, 1.0f, -1.0f}, .spacing = 2.0f, .size = {3, 1, 1}};
        grid.probes.resize(3);
        BakeLightProbes(scene, BakeSettings{}, baked, grid);

        const float left = grid.probes[0].red.x, inside = grid.probes[1].red.x, right = grid.probes[2].red.x;
        EXPECT_GT(left, 0.1f);
        EXPECT_NEAR(inside, (left + right) * 0.5f, 1e-5f);
    }

    TEST(LightmapBaker, OpenAirFogLightIsTheMiddleOfTheProbesInTheSun)
    {
        // Three probes in the sun (light around 1, 2 and 10) and one in the shade, which does not count. The sun of 4 adds a
        // quarter of it, 1, to those in the sun: 2, 3 and 11, the middle one is 3 (the bright 11 does not pull it up).
        const auto probe = [](float around, float sunVisibility)
        {
            return LightProbe{.red = {around, 0.0f, 0.0f, 0.0f}, .green = {around, 0.0f, 0.0f, 0.0f},
                              .blue = {around, 0.0f, 0.0f, 0.0f}, .sunVisibility = sunVisibility};
        };
        LightProbeGrid grid{.size = {4, 1, 1}};
        grid.probes = {probe(1.0f, 1.0f), probe(2.0f, 1.0f), probe(10.0f, 1.0f), probe(0.0f, 0.0f)};

        EXPECT_EQ(CalculateProbeFogLight(grid.probes[1], glm::vec3(4.0f)), glm::vec3(3.0f));
        EXPECT_EQ(CalculateProbeFogLight(grid.probes[3], glm::vec3(4.0f)), glm::vec3(0.0f));
        EXPECT_EQ(CalculateOpenAirFogLight(grid, glm::vec3(4.0f)), glm::vec3(3.0f));
    }

    TEST(LightmapBaker, FogLightOfProbesIsBlurredOverTheirNeighbours)
    {
        // One bright probe in the middle of 3 x 3 x 3: with weights 1 2 1 along every axis it keeps (2/4)^3 = 1/8 of
        // itself, a neighbour across a face gets (1/4)(2/4)(2/4) = 1/16. Even light stays even.
        std::vector<glm::vec3> bright(27, glm::vec3(0.0f));
        bright[13] = glm::vec3(1.0f);
        BlurProbeValues(bright, {3, 3, 3});
        EXPECT_NEAR(bright[13].x, 0.125f, 1e-6f);
        EXPECT_NEAR(bright[12].x, 0.0625f, 1e-6f);

        std::vector<glm::vec3> even(2 * 3 * 4, glm::vec3(5.0f));
        BlurProbeValues(even, {2, 3, 4});
        for (const glm::vec3& value : even)
            EXPECT_NEAR(value.x, 5.0f, 1e-5f);
    }

    TEST(LightmapBaker, FogLightDoesNotGoThroughWalls)
    {
        // Four probes in a row, 1 m apart: a sunny courtyard (1), a wall between x = 1 and x = 2, a dark hall (0.05).
        LightProbeGrid grid{.spacing = 1.0f, .size = {4, 1, 1}};
        grid.probes.resize(4);
        const std::vector<glm::vec3> before = {glm::vec3(1.0f), glm::vec3(1.0f), glm::vec3(0.05f), glm::vec3(0.05f)};
        const auto wallBetweenOneAndTwo = [](const glm::vec3& from, const glm::vec3& to)
        {
            return std::min(from.x, to.x) < 1.5f && std::max(from.x, to.x) > 1.5f;
        };

        // The courtyard probe by the wall takes the light of the hall; the one beyond and the hall keep theirs.
        std::vector<glm::vec3> values = before;
        SealProbeValuesAcrossWalls(values, grid, wallBetweenOneAndTwo);
        EXPECT_FLOAT_EQ(values[0].x, 1.0f);
        EXPECT_FLOAT_EQ(values[1].x, 0.05f);
        EXPECT_FLOAT_EQ(values[2].x, 0.05f);
        EXPECT_FLOAT_EQ(values[3].x, 0.05f);

        // No wall: a shaft of sun in a room stays as it is.
        values = before;
        SealProbeValuesAcrossWalls(values, grid, [](const glm::vec3&, const glm::vec3&) { return false; });
        EXPECT_EQ(values, before);
    }

    TEST(LightmapBaker, OpenSunIsDarkUnderARoofButNotUnderACross)
    {
        // Columns of 3 probes, 1 m apart, all of them in the sun. A roof between the heights 1 and 2 over x 0..3, and
        // something small over the single column x = 7, z = 2.
        LightProbeGrid grid{.origin = glm::vec3(0.0f), .spacing = 1.0f, .size = glm::ivec3(10, 3, 5)};
        grid.probes.assign(10u * 3u * 5u, LightProbe{.sunVisibility = 0.8f});
        const std::vector<float> openSun = CalculateOpenSun(grid, [](const glm::vec3& from, const glm::vec3& to)
        {
            EXPECT_FLOAT_EQ(to.y, from.y + 1.0f);
            return from.y == 1.0f && (from.x <= 3.0f || (from.x == 7.0f && from.z == 2.0f));
        });

        ASSERT_EQ(openSun.size(), grid.probes.size());
        for (std::size_t index = 0; index < openSun.size(); ++index)
        {
            const glm::vec3 position = CalculateProbePosition(grid, index);
            const bool isUnderRoof = position.x <= 3.0f && position.y <= 1.0f;
            EXPECT_FLOAT_EQ(openSun[index], isUnderRoof ? 0.0f : 0.8f)
                << position.x << ", " << position.y << ", " << position.z;
        }
    }

    TEST(LightmapBaker, ProbesFillTheBoxAroundTheFaces)
    {
        // A floor of 4 x 4 m: probes every meter from one edge to the other, 5 x 1 x 5.
        const BakeScene scene = MakeScene({Square(0.0, 0.0, 128.0, 128.0, 0.0)});
        const LightProbeGrid grid = PlaceLightProbes(scene.atlas, 1.0f);

        EXPECT_EQ(grid.size, glm::ivec3(5, 1, 5));
        EXPECT_EQ(grid.probes.size(), 25u);
        EXPECT_EQ(CalculateProbePosition(grid, 0), glm::vec3(0.0f, 0.0f, -4.0f));
        EXPECT_EQ(CalculateProbePosition(grid, 24), glm::vec3(4.0f, 0.0f, 0.0f));
    }

    TEST(LightmapBaker, FineProbesFillOnlyTheBoxAboveTheirArea)
    {
        // A floor of 4 x 4 m, the area its west half (map x 0..64): probes every meter over x 0..2 m, 3 x 1 x 5.
        const BakeScene scene = MakeScene({Square(0.0, 0.0, 128.0, 128.0, 0.0)});
        const LightProbeGrid grid = PlaceLightProbes(scene.atlas, 1.0f, glm::dvec4(-100.0, -100.0, 64.0, 200.0));

        EXPECT_EQ(grid.size, glm::ivec3(3, 1, 5));
        EXPECT_EQ(CalculateProbePosition(grid, 0), glm::vec3(0.0f, 0.0f, -4.0f));

        // An area beside the faces: no probes.
        EXPECT_TRUE(PlaceLightProbes(scene.atlas, 1.0f, glm::dvec4(500.0, 500.0, 600.0, 600.0)).probes.empty());
    }

    // How long the chapel takes to bake on this computer, with all its lights (run by name, it is not a check).
    TEST(LightmapBaker, FinalQualityIsTheUsualSettings)
    {
        const BakeSettings final = GetBakeSettings(BakeQuality::Final);
        const BakeSettings usual;
        EXPECT_EQ(final.sampleCount, usual.sampleCount);
        EXPECT_EQ(final.indirectRayCount, usual.indirectRayCount);
        EXPECT_EQ(final.bounceCount, usual.bounceCount);
        EXPECT_EQ(final.probeRayCount, usual.probeRayCount);
    }

    TEST(LightmapBaker, DraftQualityDoesLessOfEveryWork)
    {
        const BakeSettings final = GetBakeSettings(BakeQuality::Final);
        const BakeSettings draft = GetBakeSettings(BakeQuality::Draft);
        EXPECT_LT(draft.sampleCount, final.sampleCount);
        EXPECT_LT(draft.indirectRayCount, final.indirectRayCount);
        EXPECT_GT(draft.indirectSpacing, final.indirectSpacing);
        EXPECT_LT(draft.bounceCount, final.bounceCount);
        EXPECT_GE(draft.bounceCount, 1);
        EXPECT_LT(draft.probeRayCount, final.probeRayCount);
        // The probes stay where they were: the models are lit from the same places, only more coarsely.
        EXPECT_EQ(draft.probeSpacing, final.probeSpacing);
    }

    TEST(LightmapBaker, DISABLED_BenchmarkChapel)
    {
        const auto map = World::LoadMapFile(std::filesystem::path(ABOMINATION_TEST_ASSETS_DIRECTORY) / "Maps" / "Chapel.map");
        ASSERT_TRUE(map.has_value());
        const std::optional<World::MapEntity> world = World::GatherWorld(*map);
        ASSERT_TRUE(world.has_value());
        World::LevelMesh mesh =
            World::BuildLevelMesh(*world, [](const std::string&) { return glm::ivec2(64); }, World::ReadMapFires(*map));

        BakeScene scene{.atlas = std::move(mesh.lightmap), .skyPolygons = std::move(mesh.skyPolygons),
                        .sun = World::ReadMapSun(*world)};
        const auto addLight = [&scene](const World::MapLight& mapLight, int fire)
        {
            scene.lights.push_back(BakeLight{.position = mapLight.transform.position,
                                             .direction = mapLight.transform.rotation * glm::vec3(0.0f, 0.0f, -1.0f),
                                             .light = mapLight.light,
                                             .fire = fire});
        };

        // The fires are numbered in the order of the entities, as ReadMapFires lists them.
        int fireCount = 0;
        for (const World::MapEntity& entity : map->entities)
        {
            if (const std::optional<World::MapLight> light = World::ReadMapLight(entity); light.has_value())
                addLight(*light, World::NoFire);
            else if (const std::optional<World::MapLightSource> source = World::ReadMapLightSource(entity);
                     source.has_value() && source->light.has_value())
                addLight(*source->light, fireCount++);
        }

        // Both qualities, the final first: what a bake for the game costs, and how much faster a draft is.
        for (const BakeQuality quality : {BakeQuality::Final, BakeQuality::Draft})
        {
            std::atomic<int> facesDone = 0;
            const auto start = std::chrono::steady_clock::now();
            const BakeResult baked = BakeLevel(scene, GetBakeSettings(quality), facesDone);
            const std::chrono::duration<double> time = std::chrono::steady_clock::now() - start;
            std::cout << (quality == BakeQuality::Final ? "Final: " : "Draft: ") << scene.atlas.faces.size() << " faces, "
                      << scene.lights.size() << " lights, " << baked.probes.probes.size() << " probes, baked in "
                      << time.count() << " s\n";
        }

        // How many faces flicker, and how many with every number of fires.
        std::array<int, World::MaximumFiresPerFace + 1> facesByFireCount{};
        for (const World::LightmapFace& face : scene.atlas.faces)
            ++facesByFireCount[std::ranges::count_if(face.fires, [](int fire) { return fire != World::NoFire; })];
        std::cout << "Faces with 0..4 fires:";
        for (const int count : facesByFireCount)
            std::cout << ' ' << count;
        std::cout << '\n';
    }

    TEST(LightmapBaker, BlurKeepsEvenLightAndSpreadsASpeckle)
    {
        // Even light stays as it is, at the edges too.
        std::vector<glm::vec3> even(6 * 4, glm::vec3(2.0f));
        BlurLightGrid(even, 6, 4);
        for (const glm::vec3& value : even)
            EXPECT_NEAR(value.x, 2.0f, 1e-5f);

        // A single bright place in the middle of 9 x 9 keeps (6/16)^2 of itself and gives the rest to its neighbours; far
        // enough from the edges, nothing is lost: the sum stays 1.
        std::vector<glm::vec3> speckle(9 * 9, glm::vec3(0.0f));
        speckle[4 * 9 + 4] = glm::vec3(1.0f);
        BlurLightGrid(speckle, 9, 9);
        EXPECT_NEAR(speckle[4 * 9 + 4].x, 36.0f / 256.0f, 1e-5f);
        EXPECT_NEAR(speckle[4 * 9 + 5].x, 24.0f / 256.0f, 1e-5f);
        EXPECT_NEAR(speckle[0].x, 0.0f, 1e-6f);
        float sum = 0.0f;
        for (const glm::vec3& value : speckle)
            sum += value.x;
        EXPECT_NEAR(sum, 1.0f, 1e-5f);
    }
}
