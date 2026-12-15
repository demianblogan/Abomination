#pragma once

#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Abomination
{
    // The benchmark route (--route): the player walks through the level by themself, the way someone plays it, and the
    // game measures every frame on the way. A view that stands still (--benchmark, --sweep) compares two versions of one
    // place well, but it never shows what moving costs: models and lights coming into view, the far parts of the town
    // turning up behind a corner, the frames that stutter. The route does: it reports the average FPS and the 1% lows
    // (the slowest frames, the stutter a player feels) of the whole walk and of every part of it.
    //
    // The route is a list of stops. The player turns towards the next stop and walks to it with the key "forward" held,
    // as a player would (so the physics, the steps and the footsteps cost what they cost in a game); at some stops they
    // stand and look around once, slowly, so every direction of that place is measured. Only the ticks steer, so two runs
    // walk the same way whatever the frame rate is.

    // One stop of a route: the part of the level it belongs to (the name in the report), where it is (map units, x east,
    // y north, like an entity in TrenchBroom; the height does not matter, the player walks on the ground), and how many
    // seconds the player looks around there (0: they walk on at once).
    struct RouteStop
    {
        std::string_view section;
        double x = 0.0;
        double y = 0.0;
        float lookAroundSeconds = 0.0f;
    };

    // The route through Chapel.map: the square of the town, the bridge, the courtyard, the nave of the chapel, out of its
    // side door into the graveyard, down its alley and out of its gate into the courtyard again. About a minute.
    [[nodiscard]] std::span<const RouteStop> GetChapelRoute();

    // What the player does in one tick of the route: where they look (radians, see Gameplay/Camera/MouseLook.h) and
    // whether they hold "forward".
    struct RouteCommand
    {
        float yaw = 0.0f;
        float pitch = 0.0f;
        bool isWalking = false;
    };

    class BenchmarkRoute
    {
    public:
        // Seconds the player stands still before the route starts: the first frames after loading are slow for reasons a
        // player does not see again (shaders and textures reaching the GPU), and they are not measured. 5 s: about 4.4 s
        // after a window shows its first frame, Windows changes how it shows them, and one frame waits for it (150 ms on
        // the Intel laptop, in a window and in fullscreen alike; black frames shown now and then while loading did not
        // move it). A game that starts in a menu has it there.
        static constexpr float WarmUpSeconds = 5.0f;

        // A stop is reached this close (meters, along the ground): the player does not have to stand on its exact spot.
        static constexpr float ReachedDistance = 0.75f;

        // How fast the player turns while walking (radians per second): quick, but not a jump of the view.
        static constexpr float TurnSpeed = glm::radians(240.0f);

        // A stop more than this far to the side (radians) makes the player stop and turn first, so they do not walk wide
        // around a corner into a wall.
        static constexpr float WalkingAngle = glm::radians(45.0f);

        // The player is stuck (a wall, a prop or a fence on the way) when they come no closer to the stop by
        // StuckDistance meters in StuckSeconds: the route ends, and the report says where.
        static constexpr float StuckSeconds = 3.0f;
        static constexpr float StuckDistance = 0.25f;

        // stops: the route (at least one stop); startYaw: where the player looks when the route starts.
        BenchmarkRoute(std::span<const RouteStop> stops, float startYaw);

        // Once per tick, before the player moves: position is where the player is now (game coordinates, meters).
        // Returns what the player does in this tick.
        RouteCommand Tick(const glm::vec3& position, float tickDuration);

        // Where the player looks between the last two ticks, for drawing a frame (factor 0: the tick before the last,
        // 1: the last): the view turns smoothly even when there are more frames than ticks.
        [[nodiscard]] RouteCommand Interpolate(float factor) const;

        // Still standing before the start: the frames are not measured.
        [[nodiscard]] bool IsWarmingUp() const { return m_warmUpLeft > 0.0f; }

        // The last stop is done (or the player got stuck): the game can close.
        [[nodiscard]] bool IsDone() const { return m_stopIndex >= m_stops.size(); }

        // The section of the stop the player is going to (or looking around at); empty when done.
        [[nodiscard]] std::string_view GetSection() const;

        // The stop the player got stuck on the way to; empty if they were never stuck.
        [[nodiscard]] std::optional<std::size_t> GetStuckStop() const { return m_stuckStop; }

    private:
        // The stop is reached: look around there if it says so, else go on to the next one.
        void ReachStop();

        std::span<const RouteStop> m_stops;
        std::size_t m_stopIndex = 0;

        // What the player does in the last tick and in the one before (see Interpolate).
        RouteCommand m_command;
        RouteCommand m_previousCommand;

        float m_warmUpLeft = WarmUpSeconds;

        // Seconds left of looking around at the current stop; 0 while walking.
        float m_lookAroundLeft = 0.0f;

        // The closest the player came to the current stop so far (meters), and the seconds since they came closer by
        // StuckDistance.
        float m_closestDistance = 0.0f;
        float m_secondsWithoutProgress = 0.0f;

        std::optional<std::size_t> m_stuckStop;
    };

    // The frames measured on a route, kept by section, and the report made of them.
    class RouteMeasurement
    {
    public:
        // After every measured frame: the section the player was in, how long the frame lasted (seconds) and, if a
        // measurement of the GPU came in, how long the GPU worked on a frame (milliseconds; a frame or two old).
        void AddFrame(std::string_view section, float frameSeconds, std::optional<float> GPUMilliseconds);

        // The averages of a set of frames.
        struct Summary
        {
            int frameCount = 0;
            float seconds = 0.0f;
            float averageFPS = 0.0f;
            // The FPS of the slowest 1% of the frames (their average time): what a player feels as stutter.
            float onePercentLowFPS = 0.0f;
            float slowestFrameMilliseconds = 0.0f;
            float GPUMilliseconds = 0.0f;
        };

        // All the frames, or those of one section (in the order the route reached them).
        [[nodiscard]] Summary Summarize() const;
        [[nodiscard]] Summary Summarize(std::string_view section) const;
        [[nodiscard]] const std::vector<std::string>& GetSections() const { return m_sectionNames; }

        // The table of the report: everything, then each section. stuckSection: the section the player got stuck in
        // (the report says so), empty if they walked the whole route.
        [[nodiscard]] std::string FormatReport(std::string_view stuckSection) const;

    private:
        struct Frames
        {
            std::vector<float> milliseconds;
            double GPUMillisecondsSum = 0.0;
            int GPUCount = 0;
        };

        [[nodiscard]] static Summary Summarize(const std::vector<const Frames*>& frames);

        // In the order the route reached them; m_frames[i] belongs to m_sectionNames[i].
        std::vector<std::string> m_sectionNames;
        std::vector<Frames> m_frames;
    };

    // The file the route writes its report into, next to the executable (Tools/Profiling/Capture.ps1 -Route keeps it).
    inline constexpr std::string_view RouteReportFileName = "Route.txt";
}
