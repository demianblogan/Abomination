#include "Baking/LightmapBaker.h"

#include "Baking/RayTracer.h"
#include "Core/Profiling/ProfileZone.h"
#include "World/MapCoordinates.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <thread>

namespace Abomination::Baking
{
    namespace
    {
        // The id of a triangle of the sky; the triangles of faces have the index of their face in the atlas.
        constexpr std::uint32_t SkyId = std::numeric_limits<std::uint32_t>::max();

        // A ray starts this far in front of its surface (meters), or it would hit the surface it starts on.
        constexpr float RayOffset = 0.02f;

        // How far a ray to the sun goes: beyond the whole level.
        constexpr float SunRayLength = 1000.0f;

        // The golden angle (radians): points k * GoldenAngle around a circle never line up, so a few of them cover a disc
        // evenly (as the seeds of a sunflower).
        constexpr float GoldenAngle = 2.39996323f;

        // The triangles of the faces and of the sky, in meters, for the rays.
        std::vector<Triangle> CollectTriangles(const BakeScene& scene)
        {
            std::vector<Triangle> triangles;
            const auto addPolygon = [&triangles](const Core::ConvexPolygon& polygon, std::uint32_t id)
            {
                for (std::size_t i = 1; i + 1 < polygon.size(); ++i)
                    triangles.push_back(Triangle{.a = World::ConvertMapPosition(polygon[0]),
                                                 .b = World::ConvertMapPosition(polygon[i]),
                                                 .c = World::ConvertMapPosition(polygon[i + 1]),
                                                 .id = id});
            };
            for (std::size_t face = 0; face < scene.atlas.faces.size(); ++face)
                addPolygon(scene.atlas.faces[face].polygon, static_cast<std::uint32_t>(face));
            for (const Core::ConvexPolygon& polygon : scene.skyPolygons)
                addPolygon(polygon, SkyId);
            return triangles;
        }

        // Two directions at right angles to direction (length 1), and to each other.
        void CalculatePerpendiculars(const glm::vec3& direction, glm::vec3& first, glm::vec3& second)
        {
            const glm::vec3 helper = std::abs(direction.y) < 0.9f ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
            first = glm::normalize(glm::cross(helper, direction));
            second = glm::cross(direction, first);
        }

        // Point number index of count spread evenly over a disc of radius 1 (sunflower pattern), turned by turn (radians):
        // every luxel turns its pattern differently, so the steps of a soft edge do not line up into stripes.
        glm::vec2 SpreadOverDisc(int index, int count, float turn)
        {
            const float radius = std::sqrt((index + 0.5f) / count);
            const float angle = index * GoldenAngle + turn;
            return {radius * std::cos(angle), radius * std::sin(angle)};
        }

        // A turn for every luxel that looks random but is always the same (a hash of its place), so every bake gives the
        // same lightmap.
        float CalculateTurn(int x, int y)
        {
            std::uint32_t hash = static_cast<std::uint32_t>(x) * 73856093u ^ static_cast<std::uint32_t>(y) * 19349663u;
            hash = (hash ^ (hash >> 13)) * 1274126177u;
            return (hash & 0xFFFFu) / 65535.0f * 6.2831853f;
        }

        // How much of the light reaches this point if nothing stands in the way: weaker with the square of the distance,
        // faded out at the range, for a spot also towards the edge of its cone. The same as ReachLight of Lit.frag.
        float CalculateFalloff(const BakeLight& lamp, const glm::vec3& towardsLight, float distanceSquared)
        {
            const float range = lamp.light.range;
            const float ratioSquared = distanceSquared / (range * range);
            const float window = std::clamp(1.0f - ratioSquared * ratioSquared, 0.0f, 1.0f);
            float falloff = window * window / std::max(distanceSquared, 0.01f);
            if (lamp.light.type == Renderer::LightType::Spot)
            {
                const float cosine = glm::dot(lamp.direction, -towardsLight);
                const float outer = std::cos(lamp.light.outerConeAngle), inner = std::cos(lamp.light.innerConeAngle);
                const float t = std::clamp((cosine - outer) / std::max(inner - outer, 1e-4f), 0.0f, 1.0f);
                falloff *= t * t * (3.0f - 2.0f * t);
            }
            return falloff;
        }

        // Point number index of count spread evenly over a square of side 1 around 0 (a Fibonacci lattice: rows at
        // (index + 0.5) / count, each moved across by the golden ratio, so no two line up), shifted by shift and wrapped
        // around inside the square: every luxel shifts its pattern differently, so the luxels of a face do not all sample
        // the same spots.
        glm::vec2 SpreadOverSquare(int index, int count, const glm::vec2& shift)
        {
            const glm::vec2 point((index + 0.5f) / count + shift.x, index * 0.618034f + shift.y);
            return point - glm::floor(point) - 0.5f;
        }

        // The light straight from the lights and the sun at one point of a luxel (position and normal in meters), with one
        // ray to each: sample is the number of the point, for the spot of the light the ray aims at.
        glm::vec3 LightPoint(const BakeScene& scene, const BakeSettings& settings, const BoundingVolumeHierarchy& tree,
                             const glm::vec3& position, const glm::vec3& normal, int sample, float turn)
        {
            glm::vec3 light(0.0f);
            const glm::vec3 start = position + normal * RayOffset;

            // The point of the light (or of the sun) the ray aims at is another number than the point of the luxel it
            // starts from: with the same number, the first point of the luxel would always aim at the middle of the light,
            // and the errors of the two patterns would add up instead of cancelling. Times 5 and wrapped around gives every
            // number once when the count is not a multiple of 5.
            const int onLight = sample * 5 % settings.sampleCount;

            for (const BakeLight& lamp : scene.lights)
            {
                const glm::vec3 toLight = lamp.position - position;
                const float distanceSquared = glm::dot(toLight, toLight);
                if (distanceSquared >= lamp.light.range * lamp.light.range)
                    continue;
                const glm::vec3 towardsLight = toLight / std::sqrt(distanceSquared);
                const float facing = glm::dot(normal, towardsLight);
                if (facing <= 0.0f)
                    continue;
                const float falloff = CalculateFalloff(lamp, towardsLight, distanceSquared);
                if (falloff <= 0.0f)
                    continue;

                // The ray aims at a point of a disc as large as the light, turned to face the luxel.
                glm::vec3 across, up;
                CalculatePerpendiculars(towardsLight, across, up);
                const glm::vec2 onDisc = SpreadOverDisc(onLight, settings.sampleCount, turn) * lamp.light.radius;
                const glm::vec3 way = lamp.position + across * onDisc.x + up * onDisc.y - start;
                const float length = glm::length(way);
                if (!tree.IsOccluded(start, way / length, length - RayOffset))
                    light += lamp.light.color * lamp.light.intensity * falloff * facing;
            }

            // The sun: a ray that reaches the sky (or leaves the level) brings its light.
            const glm::vec3 towardsSun = scene.sun.towardsSun;
            const float facingSun = glm::dot(normal, towardsSun);
            if (facingSun > 0.0f && scene.sun.intensity > 0.0f)
            {
                glm::vec3 across, up;
                CalculatePerpendiculars(towardsSun, across, up);
                const glm::vec2 onDisc = SpreadOverDisc(onLight, settings.sampleCount, turn) * std::tan(settings.sunAngle);
                const glm::vec3 direction = glm::normalize(towardsSun + across * onDisc.x + up * onDisc.y);
                const std::optional<RayHit> hit = tree.Intersect(start, direction, SunRayLength);
                if (!hit.has_value() || tree.GetTriangles()[hit->triangle].id == SkyId)
                    light += scene.sun.color * scene.sun.intensity * facingSun;
            }

            return light;
        }

        // Bakes one face: every luxel of its grid as the average of its points (see BakeSettings::sampleCount), then the
        // border copied from the edge of the grid.
        std::vector<glm::vec3> BakeFace(const BakeScene& scene, const BakeSettings& settings,
                                        const BoundingVolumeHierarchy& tree, const World::LightmapFace& face)
        {
            const glm::vec3 normal = glm::normalize(World::ConvertMapDirection(face.normal));
            const int border = World::LightmapBorder;
            const int width = face.size.x - 2 * border, height = face.size.y - 2 * border;
            std::vector<glm::vec3> luxels(static_cast<std::size_t>(face.size.x) * static_cast<std::size_t>(face.size.y));
            const auto at = [&](int s, int t) -> glm::vec3&
            {
                return luxels[static_cast<std::size_t>(t + border) * static_cast<std::size_t>(face.size.x) + s + border];
            };

            for (int t = 0; t < height; ++t)
                for (int s = 0; s < width; ++s)
                {
                    // The same hash turns the pattern of the light and shifts the points over the luxel.
                    const float turn = CalculateTurn(face.position.x + s, face.position.y + t);
                    const glm::vec2 shift(turn * 0.15915494f, std::fmod(turn * 1.6180340f, 1.0f));
                    glm::vec3 sum(0.0f);
                    for (int sample = 0; sample < settings.sampleCount; ++sample)
                    {
                        const glm::vec2 offset = SpreadOverSquare(sample, settings.sampleCount, shift);
                        const glm::vec3 position = World::ConvertMapPosition(
                            World::CalculateLuxelPosition(face, scene.atlas.luxelSize, s + offset.x, t + offset.y));
                        sum += LightPoint(scene, settings, tree, position, normal, sample, turn);
                    }
                    at(s, t) = sum / static_cast<float>(settings.sampleCount);
                }

            // The border: every luxel takes the value of the nearest luxel of the grid.
            for (int t = -border; t < height + border; ++t)
                for (int s = -border; s < width + border; ++s)
                    if (s < 0 || t < 0 || s >= width || t >= height)
                        at(s, t) = at(std::clamp(s, 0, width - 1), std::clamp(t, 0, height - 1));
            return luxels;
        }
    }

    BakedLightmap BakeDirectLight(const BakeScene& scene, const BakeSettings& settings, std::atomic<int>& facesDone,
                                  std::stop_token stop)
    {
        PROFILE_ZONE();

        const BoundingVolumeHierarchy tree(CollectTriangles(scene));
        BakedLightmap baked(scene.atlas.faces.size());

        // Every worker takes the next face not taken yet, until none are left. Every face has its own luxels, so the
        // workers never write to the same place.
        std::atomic<std::size_t> nextFace{0};
        const auto work = [&]()
        {
            for (std::size_t face = nextFace++; face < scene.atlas.faces.size() && !stop.stop_requested(); face = nextFace++)
            {
                baked[face] = BakeFace(scene, settings, tree, scene.atlas.faces[face]);
                ++facesDone;
            }
        };
        {
            std::vector<std::jthread> workers;
            const unsigned threadCount = std::max(1u, std::thread::hardware_concurrency());
            for (unsigned i = 0; i < threadCount; ++i)
                workers.emplace_back(work);
        }
        return baked;
    }

    BackgroundBake::~BackgroundBake()
    {
        Cancel();
    }

    BackgroundBake& BackgroundBake::operator=(BackgroundBake&& other) noexcept
    {
        if (this != &other)
        {
            Cancel();
            m_state = std::move(other.m_state);
            m_thread = std::move(other.m_thread);
        }
        return *this;
    }

    void BackgroundBake::Start(BakeScene scene, const BakeSettings& settings)
    {
        Cancel();

        m_state = std::make_unique<State>();
        m_state->scene = std::move(scene);
        m_state->startTime = std::chrono::steady_clock::now();

        // The thread gets the state by pointer: the object may move, the state does not. The stop token of the jthread is
        // passed on to the workers, so Cancel (or the destructor) ends them after the faces they are baking.
        m_thread = std::jthread([state = m_state.get(), settings](std::stop_token stop)
        {
            state->result = BakeDirectLight(state->scene, settings, state->facesDone, stop);
            state->isDone = true;
        });
    }

    void BackgroundBake::Cancel()
    {
        if (m_thread.joinable())
        {
            m_thread.request_stop();
            m_thread.join();
        }
        m_thread = {};
        m_state.reset();
    }

    bool BackgroundBake::IsRunning() const noexcept
    {
        return m_state != nullptr;
    }

    float BackgroundBake::GetProgress() const noexcept
    {
        if (m_state == nullptr || m_state->scene.atlas.faces.empty())
            return 0.0f;
        return static_cast<float>(m_state->facesDone) / static_cast<float>(m_state->scene.atlas.faces.size());
    }

    float BackgroundBake::GetElapsedSeconds() const noexcept
    {
        if (m_state == nullptr)
            return 0.0f;
        return std::chrono::duration<float>(std::chrono::steady_clock::now() - m_state->startTime).count();
    }

    std::optional<BakedLightmap> BackgroundBake::TakeResult()
    {
        if (m_state == nullptr || !m_state->isDone)
            return std::nullopt;
        m_thread.join();
        BakedLightmap result = std::move(m_state->result);
        m_state.reset();
        return result;
    }
}
