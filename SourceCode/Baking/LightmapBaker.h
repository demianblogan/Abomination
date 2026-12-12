#pragma once

#include "Baking/LightProbes.h"
#include "Baking/RayTracer.h"
#include "Core/Math/ConvexPolygon.h"
#include "Renderer/Light.h"
#include "World/LightmapAtlas.h"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <atomic>
#include <chrono>
#include <memory>
#include <optional>
#include <stop_token>
#include <thread>
#include <vector>

// Baking the light of a level into its lightmap (see Documentation/ARCHITECTURE.md, section 6, lightmaps): for every
// luxel of every face, how much light reaches it. Rays find out what stands between the luxel and every light (see
// RayTracer.h), so the lightmap holds the shadows of everything that never moves.
namespace Abomination::Baking
{
    // A light that never moves, as the baker needs it: where it is and where it points, in game coordinates (meters).
    struct BakeLight
    {
        glm::vec3 position{0.0f};
        glm::vec3 direction{0.0f, -1.0f, 0.0f};
        Renderer::Light light;

        // A fire: its number among the fires of the level (see World::ReadMapFires), World::NoFire for any other light.
        // Its light flickers in the game (see Renderer::Flicker). It is baked at its steady light like every light, and
        // on the faces it is one of the fires of (World::LightmapFace::fires) its light is baked apart too (see
        // BakedFires), so the game can make the walls around it brighter and dimmer with it.
        int fire = World::NoFire;
    };

    // The light of the fires of every face apart from the rest, in the order of the atlas: for every luxel of a face
    // (borders included, as in BakedLightmap), the light of each of its fires (see World::LightmapFace::fires, a channel
    // for each place) as if the fire were white with an intensity of 1: what reaches the luxel, already times how much the
    // surface faces the fire, and 0 in its shadow. Times the color and intensity of the fire it is the light the fire
    // brings, so a fire burning brighter than its steady light by some part adds that part of it to the lightmap.
    using BakedFires = std::vector<std::vector<glm::vec4>>;

    // Everything a bake needs: the faces (their places in the lightmap), the faces of the sky (in map units: a ray that
    // reaches one sees the sky), the lights, the sun and the light of the sky (see Renderer::Sun::skyColor).
    struct BakeScene
    {
        World::LightmapAtlas atlas;
        std::vector<Core::ConvexPolygon> skyPolygons;
        std::vector<BakeLight> lights;
        Renderer::Sun sun;

        // How much of the light falling on every face it reflects, in the order of the atlas (linear values, 0..1): the
        // average color of its texture. A face without a value reflects half of every color.
        std::vector<glm::vec3> faceAlbedos;

        // How much light passes through every face, in the order of the atlas (linear values, 0..1 for each color): 0 for
        // a wall, a color for stained glass. A ray (to the sun, to the sky, to the faces around) that meets a face letting
        // light through goes on behind it, its light times that color. A pane is a thin box, so a ray crosses two of its
        // faces: each lets through the square root of the color of the whole pane. A face without a value lets nothing
        // through.
        std::vector<glm::vec3> faceTransmittances;

        // What casts shadows without a lightmap of its own (game meters): the models standing in the level and the grass.
        // Rays stop at them, so they shade the faces around, but they are not lit, and the light they would reflect is
        // left out (a ray that hits one brings nothing: under a bush the ground also gets less of the sky). Their ids are
        // not used.
        std::vector<Triangle> shadowCasters;

        // Where the fine probes stand (x0, y0, x1, y1 in map units; see PlaceLightProbes): the map says it ("_probe_area"
        // of the worldspawn). Without it the fine probes fill the whole level, and there are no coarse ones.
        std::optional<glm::dvec4> fineProbeArea;
    };

    // How carefully to bake: more rays give smoother edges of shadows and take longer.
    struct BakeSettings
    {
        // Points spread over the area of every luxel (a square of the luxel size around it): from each, one ray to every
        // light it can see (aimed at a point spread over the size of the light) and one to the sun (spread over sunAngle
        // around its direction, radians: the sun is not a point either). The part of them that arrive is how much of a
        // light the luxel gets: a soft edge of a shadow, and the shadow of a bar thinner than a luxel as a calm half shade
        // instead of a ripple.
        int sampleCount = 16;
        float sunAngle = 0.02f;

        // The light that comes from everywhere around (see BakeLightmap): rays spread over the half of all directions in
        // front of a luxel. Those that reach the sky bring its light, those that hit a face the light that face reflects.
        // This light changes slowly across a face, so it is measured only at every indirectSpacing-th luxel in both
        // directions and blended between them: 4 times less work for a spacing of 2. 256 rays: with 64 the dark hall of the
        // chapel was speckled, a few rays more or less on the wall by a torch making one place much brighter than the next.
        int indirectRayCount = 256;
        int indirectSpacing = 2;

        // The light reflected again: what the bounce before brought (the sky that came in through a window and fell on
        // the floor, the patch of sun on a wall) reflected once more, so the light from the windows spreads over the whole
        // hall. Every bounce is weaker and smoother than the one before, so it is measured with fewer rays and further
        // apart. bounceCount counts every bounce, the first one (above) included; 0 bakes only the direct light.
        int bounceCount = 3;
        int bounceRayCount = 64;
        int bounceSpacing = 4;

        // The light probes (see LightProbes.h): one every probeSpacing meters in every direction, each with probeRayCount
        // rays spread over the whole sphere around it.
        float probeSpacing = 1.0f;
        int probeRayCount = 128;

        // The coarse probes over the whole level, when the fine ones fill only an area of it (BakeScene::fineProbeArea).
        float coarseProbeSpacing = 4.0f;
    };

    // How carefully a lightmap is baked:
    //   Final - the settings above: soft calm shadows, light spread over the whole hall. For the game and for judging it.
    //   Draft - several times faster, for moving a light or a wall and seeing at once where the light falls: fewer points
    //           per luxel (shadow edges more stepped), fewer rays and one bounce less (the light grainier and a little
    //           darker far from the windows).
    enum class BakeQuality
    {
        Final,
        Draft,
    };

    [[nodiscard]] BakeSettings GetBakeSettings(BakeQuality quality);

    // Smooths a grid of light (width x height values, row by row) in place: every value becomes a weighted average of the
    // 5 x 5 values around it, weights 1 4 6 4 1 along each direction (twice 1 2 1: close to a Gaussian), the grid repeating
    // its edge values beyond its edges. The light from everywhere is measured with a limited number of rays, and in a dark
    // hall a few of them hitting the wall by a torch made one place several times brighter than its neighbour: speckles
    // that a higher exposure showed. That light changes slowly across a face by nature, so averaging over neighbours
    // removes the noise without losing anything real. Only within one face: light never crosses into another.
    void BlurLightGrid(std::vector<glm::vec3>& values, int width, int height);

    // The baked light of every face, in the order of the atlas: the luxels of its rectangle (see LightmapFace::size,
    // borders included), row by row. A face is stored on its own, not in a whole atlas: most of the atlas is empty, and
    // the whole of it in floats would take 200 MB.
    using BakedLightmap = std::vector<std::vector<glm::vec3>>;

    // The light straight from the lights and the sun on every luxel, in linear values: the light on a surface, in the
    // units of Renderer::Light (3 lights a white surface fully), already times how much the surface faces the light. Uses
    // every core of the processor. facesDone counts the faces finished, for a progress bar; a stop requested through stop
    // ends it early (the result is then incomplete). The light of the fires is measured by the same rays and written
    // into fires, if given (see BakedFires).
    [[nodiscard]] BakedLightmap BakeDirectLight(const BakeScene& scene, const BakeSettings& settings,
                                                std::atomic<int>& facesDone, std::stop_token stop = {},
                                                BakedFires* fires = nullptr);

    // The whole light of every luxel: the direct light (see BakeDirectLight), then the light from everywhere around, with
    // bounces. A ray from a luxel that reaches the sky brings the light of the sky (so a corner, which sees less of
    // the sky, is darker, and the inside of the chapel gets it only through its windows and door); a ray that hits the
    // front of a face brings the direct light there times the albedo of the face (a patch of sun on the floor lights the
    // walls around in the color of the floor). Every further bounce reflects what the one before brought (see
    // BakeSettings::bounceCount). facesDone counts every face once for each pass (see CountBakePasses).
    [[nodiscard]] BakedLightmap BakeLightmap(const BakeScene& scene, const BakeSettings& settings, std::atomic<int>& facesDone,
                                             std::stop_token stop = {});

    // How many times BakeLightmap goes over all the faces: once for the direct light and once for every bounce.
    [[nodiscard]] int CountBakePasses(const BakeSettings& settings) noexcept;

    // The light of every probe of grid, from the baked faces (see BakeLightmap). Every probe sends rays all around: a ray
    // that reaches the sky brings its light, one that hits the front of a face the light that face reflects, as in the
    // bounces of the lightmap. The static lights are not in the probes: the models are lit by them directly, as before. The
    // sun is apart (see LightProbe::sunVisibility). A probe inside a wall (most of its rays hit faces from behind) would
    // be black and darken the models next to the wall, so it takes the light of the probes around it instead.
    // probesDone, if given, counts the probes finished.
    void BakeLightProbes(const BakeScene& scene, const BakeSettings& settings, const BakedLightmap& baked,
                         LightProbeGrid& grid, std::stop_token stop = {}, std::atomic<int>* probesDone = nullptr);

    // Everything baked for a level: the luxels of its faces, the light of its fires on them and its light probes: the fine
    // ones, and the coarse ones over the whole level when the fine ones fill only an area (see PlaceLightProbes; else
    // empty).
    struct BakeResult
    {
        BakedLightmap faces;
        BakedFires fires;
        LightProbeGrid probes;
        LightProbeGrid coarseProbes;
    };

    // The lightmap (see BakeLightmap), then the probes of the level (see BakeLightProbes). facesDone counts the faces
    // finished in every pass; probeCount is set to the number of probes once they are placed, and probesDone counts those
    // finished.
    [[nodiscard]] BakeResult BakeLevel(const BakeScene& scene, const BakeSettings& settings, std::atomic<int>& facesDone,
                                       std::stop_token stop = {}, std::atomic<int>* probeCount = nullptr,
                                       std::atomic<int>* probesDone = nullptr);

    // A bake running on threads of its own while the game goes on: started with a scene, asked every frame how far it is
    // and whether it is done. Destroying it (or starting another) stops the running bake and waits for its threads.
    // Move-only.
    class BackgroundBake
    {
    public:
        BackgroundBake() = default;
        BackgroundBake(BackgroundBake&& other) noexcept = default;
        BackgroundBake(const BackgroundBake&) = delete;
        BackgroundBake& operator=(const BackgroundBake&) = delete;
        ~BackgroundBake();

        // Written out: the default one would replace the state before stopping the thread that still uses it.
        BackgroundBake& operator=(BackgroundBake&& other) noexcept;

        // Stops a running bake, if any, and starts baking scene.
        void Start(BakeScene scene, const BakeSettings& settings);

        // Stops the running bake; its result is thrown away.
        void Cancel();

        // A bake has been started and its result not taken yet.
        [[nodiscard]] bool IsRunning() const noexcept;

        // How far the bake is (0..1): the faces up to ProbeShare short of the end, the probes the rest; and the seconds since
        // the start.
        [[nodiscard]] float GetProgress() const noexcept;
        [[nodiscard]] float GetElapsedSeconds() const noexcept;

        // The luxels and the probes (see BakeLevel) once the bake is done, only once; nothing while it runs or if none
        // was started.
        [[nodiscard]] std::optional<BakeResult> TakeResult();

    private:
        // What the bake thread and the game share. On the heap, so it stays where it is when the object moves.
        struct State
        {
            BakeScene scene;
            int passCount = 1;
            std::atomic<int> facesDone = 0;
            std::atomic<int> probeCount = 0;
            std::atomic<int> probesDone = 0;
            std::atomic<bool> isDone = false;
            BakeResult result;
            std::chrono::steady_clock::time_point startTime;
        };

        // Declared before the thread: the thread is destroyed (stopped and joined) first, while the state still exists.
        std::unique_ptr<State> m_state;
        std::jthread m_thread;
    };
}
