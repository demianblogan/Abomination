#pragma once

#include "Core/Math/ConvexPolygon.h"
#include "Renderer/Light.h"
#include "World/LightmapAtlas.h"

#include <glm/vec3.hpp>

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
    };

    // Everything a bake needs: the faces (their places in the lightmap), the faces of the sky (in map units: a ray that
    // reaches one sees the sky), the lights and the sun.
    struct BakeScene
    {
        World::LightmapAtlas atlas;
        std::vector<Core::ConvexPolygon> skyPolygons;
        std::vector<BakeLight> lights;
        Renderer::Sun sun;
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
    };

    // The baked light of every face, in the order of the atlas: the luxels of its rectangle (see LightmapFace::size,
    // borders included), row by row. A face is stored on its own, not in a whole atlas: most of the atlas is empty, and
    // the whole of it in floats would take 200 MB.
    using BakedLightmap = std::vector<std::vector<glm::vec3>>;

    // The light straight from the lights and the sun on every luxel, in linear values: the light on a surface, in the
    // units of Renderer::Light (3 lights a white surface fully), already times how much the surface faces the light. Uses
    // every core of the processor. facesDone counts the faces finished, for a progress bar; a stop requested through stop
    // ends it early (the result is then incomplete).
    [[nodiscard]] BakedLightmap BakeDirectLight(const BakeScene& scene, const BakeSettings& settings,
                                                std::atomic<int>& facesDone, std::stop_token stop = {});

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

        // The part of the faces done (0..1) and the seconds since the start.
        [[nodiscard]] float GetProgress() const noexcept;
        [[nodiscard]] float GetElapsedSeconds() const noexcept;

        // The luxels (see BakeDirectLight) once the bake is done, only once; nothing while it runs or if none was started.
        [[nodiscard]] std::optional<BakedLightmap> TakeResult();

    private:
        // What the bake thread and the game share. On the heap, so it stays where it is when the object moves.
        struct State
        {
            BakeScene scene;
            std::atomic<int> facesDone = 0;
            std::atomic<bool> isDone = false;
            BakedLightmap result;
            std::chrono::steady_clock::time_point startTime;
        };

        // Declared before the thread: the thread is destroyed (stopped and joined) first, while the state still exists.
        std::unique_ptr<State> m_state;
        std::jthread m_thread;
    };
}
