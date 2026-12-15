#include "Application/BenchmarkRoute.h"

#include "World/MapCoordinates.h"

#include <glm/common.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <functional>
#include <limits>
#include <ranges>

namespace Abomination
{
    namespace
    {
        // Map units, x east, y north (see Tools/LevelBuilder: the door of the chapel at y 0, the nave x 0..768). The
        // stops keep to the middle of the ways: the square, the bridge (x 264..504), the path of the courtyard (x
        // 288..480), the middle of the nave between the pillars (x 176..240 and 528..592), the side door in the east wall
        // (y 880..960), the path from it to the alley of the graveyard (x 1056..1152), the gate of the alley (y -16), and
        // the strip of grass south of the fence back west into the courtyard (which reaches only to x 960 south of y -176).
        constexpr std::array ChapelRoute{
            RouteStop{"Square", 384, -2400, 6.0f},
            RouteStop{"Bridge", 384, -1984},
            RouteStop{"Bridge", 384, -1350, 6.0f},
            RouteStop{"Courtyard", 384, -704},
            RouteStop{"Courtyard", 384, -420, 6.0f},
            RouteStop{"Nave", 384, -140},
            RouteStop{"Nave", 384, 40},
            RouteStop{"Nave", 384, 560, 6.0f},
            RouteStop{"Nave", 384, 920},
            RouteStop{"Nave", 720, 920},
            RouteStop{"Graveyard", 900, 920},
            RouteStop{"Graveyard", 1104, 920},
            RouteStop{"Graveyard", 1104, 1250, 6.0f},
            RouteStop{"Graveyard", 1104, 300},
            RouteStop{"Courtyard", 1104, -100},
            RouteStop{"Courtyard", 880, -100},
            RouteStop{"Courtyard", 880, -300},
            RouteStop{"Courtyard", 720, -420},
        };

        // Where a stop is on the ground of the game: x and z in meters (the height is left out).
        glm::vec2 GetGroundPosition(const RouteStop& stop)
        {
            const glm::vec3 position = World::ConvertMapPosition({stop.x, stop.y, 0.0});
            return {position.x, position.z};
        }

        // The angle from one yaw to another the short way round: from -pi to pi.
        float CalculateTurn(float from, float to)
        {
            return std::remainder(to - from, glm::two_pi<float>());
        }
    }

    std::span<const RouteStop> GetChapelRoute()
    {
        return ChapelRoute;
    }

    BenchmarkRoute::BenchmarkRoute(std::span<const RouteStop> stops, float startYaw)
        : m_stops(stops)
    {
        m_command.yaw = startYaw;
        m_previousCommand = m_command;
        m_closestDistance = std::numeric_limits<float>::max();
    }

    RouteCommand BenchmarkRoute::Tick(const glm::vec3& position, float tickDuration)
    {
        m_previousCommand = m_command;
        m_command.isWalking = false;

        if (IsDone())
            return m_command;

        // Standing still before the start.
        if (m_warmUpLeft > 0.0f)
        {
            m_warmUpLeft -= tickDuration;
            return m_command;
        }

        // Looking around: one full turn, left, over the seconds of the stop.
        if (m_lookAroundLeft > 0.0f)
        {
            m_command.yaw += glm::two_pi<float>() / m_stops[m_stopIndex].lookAroundSeconds * tickDuration;
            m_lookAroundLeft -= tickDuration;
            if (m_lookAroundLeft <= 0.0f)
            {
                m_lookAroundLeft = 0.0f;
                ++m_stopIndex;
                m_closestDistance = std::numeric_limits<float>::max();
                m_secondsWithoutProgress = 0.0f;
            }
            return m_command;
        }

        // Walking: how far the stop is along the ground.
        const glm::vec2 toStop = GetGroundPosition(m_stops[m_stopIndex]) - glm::vec2(position.x, position.z);
        const float distance = glm::length(toStop);
        if (distance < ReachedDistance)
        {
            ReachStop();
            return m_command;
        }

        // Stuck: no closer by StuckDistance for StuckSeconds.
        if (distance < m_closestDistance - StuckDistance)
        {
            m_closestDistance = distance;
            m_secondsWithoutProgress = 0.0f;
        }
        else
        {
            m_secondsWithoutProgress += tickDuration;
            if (m_secondsWithoutProgress >= StuckSeconds)
            {
                m_stuckStop = m_stopIndex;
                m_stopIndex = m_stops.size();
                return m_command;
            }
        }

        // Turn towards the stop: the yaw that looks along (dx, dz) is atan2(-dx, -dz), since a yaw of 0 looks along -Z
        // and a positive yaw turns left, towards -X (see MouseLook.h). At most TurnSpeed per second.
        const float wantedYaw = std::atan2(-toStop.x, -toStop.y);
        const float turn = CalculateTurn(m_command.yaw, wantedYaw);
        const float maximumTurn = TurnSpeed * tickDuration;
        m_command.yaw += glm::clamp(turn, -maximumTurn, maximumTurn);

        // Walk only when the stop is ahead; far to the side, turn first.
        m_command.isWalking = std::abs(CalculateTurn(m_command.yaw, wantedYaw)) < WalkingAngle;
        return m_command;
    }

    void BenchmarkRoute::ReachStop()
    {
        m_closestDistance = std::numeric_limits<float>::max();
        m_secondsWithoutProgress = 0.0f;
        if (m_stops[m_stopIndex].lookAroundSeconds > 0.0f)
            m_lookAroundLeft = m_stops[m_stopIndex].lookAroundSeconds;
        else
            ++m_stopIndex;
    }

    RouteCommand BenchmarkRoute::Interpolate(float factor) const
    {
        RouteCommand command = m_command;
        command.yaw = m_previousCommand.yaw + CalculateTurn(m_previousCommand.yaw, m_command.yaw) * factor;
        command.pitch = glm::mix(m_previousCommand.pitch, m_command.pitch, factor);
        return command;
    }

    std::string_view BenchmarkRoute::GetSection() const
    {
        return IsDone() ? std::string_view() : m_stops[m_stopIndex].section;
    }

    void RouteMeasurement::AddFrame(std::string_view section, float frameSeconds, std::optional<float> GPUMilliseconds)
    {
        // The frames of a section the route comes back to are added to those of its first visit.
        const auto found = std::ranges::find(m_sectionNames, section);
        const auto index = static_cast<std::size_t>(found - m_sectionNames.begin());
        if (found == m_sectionNames.end())
        {
            m_sectionNames.emplace_back(section);
            m_frames.emplace_back();
        }

        Frames& frames = m_frames[index];
        frames.milliseconds.push_back(frameSeconds * 1000.0f);
        if (GPUMilliseconds.has_value())
        {
            frames.GPUMillisecondsSum += *GPUMilliseconds;
            ++frames.GPUCount;
        }
    }

    RouteMeasurement::Summary RouteMeasurement::Summarize() const
    {
        std::vector<const Frames*> all;
        for (const Frames& frames : m_frames)
            all.push_back(&frames);
        return Summarize(all);
    }

    RouteMeasurement::Summary RouteMeasurement::Summarize(std::string_view section) const
    {
        const auto found = std::ranges::find(m_sectionNames, section);
        if (found == m_sectionNames.end())
            return {};
        return Summarize({&m_frames[static_cast<std::size_t>(found - m_sectionNames.begin())]});
    }

    RouteMeasurement::Summary RouteMeasurement::Summarize(const std::vector<const Frames*>& frames)
    {
        std::vector<float> milliseconds;
        double GPUSum = 0.0;
        int GPUCount = 0;
        for (const Frames* section : frames)
        {
            milliseconds.insert(milliseconds.end(), section->milliseconds.begin(), section->milliseconds.end());
            GPUSum += section->GPUMillisecondsSum;
            GPUCount += section->GPUCount;
        }
        if (milliseconds.empty())
            return {};

        Summary summary;
        summary.frameCount = static_cast<int>(milliseconds.size());
        double sum = 0.0;
        for (const float frame : milliseconds)
            sum += frame;
        summary.seconds = static_cast<float>(sum / 1000.0);

        // The average FPS is the frames over the seconds they took (not the average of 1000 / frame, which would let the
        // many fast frames hide the slow ones).
        summary.averageFPS = static_cast<float>(summary.frameCount / (sum / 1000.0));

        // The slowest 1% (at least one frame): their average time as FPS. 1000 frames of 10 ms and 10 of 50 ms make an
        // average of about 96 FPS, but a 1% low of 20 FPS: the stutter the average hides.
        const std::size_t slowCount = std::max<std::size_t>(1, milliseconds.size() / 100);
        std::ranges::nth_element(milliseconds, milliseconds.begin() + static_cast<std::ptrdiff_t>(slowCount - 1),
                                 std::greater<>());
        double slowSum = 0.0;
        for (std::size_t index = 0; index < slowCount; ++index)
            slowSum += milliseconds[index];
        summary.onePercentLowFPS = static_cast<float>(1000.0 / (slowSum / static_cast<double>(slowCount)));
        summary.slowestFrameMilliseconds = *std::ranges::max_element(milliseconds);
        summary.GPUMilliseconds = GPUCount > 0 ? static_cast<float>(GPUSum / GPUCount) : 0.0f;
        return summary;
    }

    std::string RouteMeasurement::FormatReport(std::string_view stuckSection) const
    {
        std::string report;
        if (!stuckSection.empty())
            report += std::format("The player got stuck on the way ({}): the route did not finish.\n\n", stuckSection);

        report += std::format("{:<14} {:>8} {:>8} {:>9} {:>8} {:>11} {:>8}\n", "Section", "Seconds", "Frames", "Avg FPS",
                              "1% low", "Slowest ms", "GPU ms");
        const auto addLine = [&report](std::string_view name, const Summary& summary) {
            report += std::format("{:<14} {:>8.1f} {:>8} {:>9.1f} {:>8.1f} {:>11.1f} {:>8.2f}\n", name, summary.seconds,
                                  summary.frameCount, summary.averageFPS, summary.onePercentLowFPS,
                                  summary.slowestFrameMilliseconds, summary.GPUMilliseconds);
        };
        addLine("Whole route", Summarize());
        for (const std::string& section : m_sectionNames)
            addLine(section, Summarize(section));
        return report;
    }
}
