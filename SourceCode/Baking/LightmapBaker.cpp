#include "Baking/LightmapBaker.h"

#include "Baking/RayTracer.h"
#include "Core/Math/Units.h"
#include "Core/Profiling/ProfileZone.h"
#include "World/MapCoordinates.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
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

        // Calls bake(face index) for every face on every core: every worker takes the next face not taken yet, until none
        // are left or a stop is requested. Every face has its own luxels, so the workers never write to the same place.
        template <typename BakeOneFace>
        void ForEveryFace(std::size_t faceCount, std::atomic<int>& facesDone, std::stop_token stop,
                          const BakeOneFace& bake)
        {
            std::atomic<std::size_t> nextFace{0};
            const auto work = [&]()
            {
                for (std::size_t face = nextFace++; face < faceCount && !stop.stop_requested(); face = nextFace++)
                {
                    bake(face);
                    ++facesDone;
                }
            };
            std::vector<std::jthread> workers;
            const unsigned threadCount = std::max(1u, std::thread::hardware_concurrency());
            for (unsigned i = 0; i < threadCount; ++i)
                workers.emplace_back(work);
        }

        // A point of the game (meters) in map units: ConvertMapPosition the other way round.
        glm::dvec3 ConvertToMapPosition(const glm::vec3& position)
        {
            return glm::dvec3(position.x, -position.z, position.y) * Core::UnitsPerMeter;
        }

        // The baked light of a face at a point of it (map units), blended between the four nearest luxels like the texture
        // does it.
        glm::vec3 ReadFaceLight(const World::LightmapFace& face, double luxelSize, const std::vector<glm::vec3>& luxels,
                                const glm::dvec3& point)
        {
            const glm::dvec3 relative = point - face.origin;
            const double x = std::clamp(glm::dot(relative, face.uAxis) / luxelSize + World::LightmapBorder, 0.0,
                                        static_cast<double>(face.size.x - 1));
            const double y = std::clamp(glm::dot(relative, face.vAxis) / luxelSize + World::LightmapBorder, 0.0,
                                        static_cast<double>(face.size.y - 1));
            const int x0 = static_cast<int>(x), y0 = static_cast<int>(y);
            const int x1 = std::min(x0 + 1, face.size.x - 1), y1 = std::min(y0 + 1, face.size.y - 1);
            const float fx = static_cast<float>(x - x0), fy = static_cast<float>(y - y0);
            const auto at = [&](int column, int row) { return luxels[static_cast<std::size_t>(row) * face.size.x + column]; };
            return glm::mix(glm::mix(at(x0, y0), at(x1, y0), fx), glm::mix(at(x0, y1), at(x1, y1), fx), fy);
        }

        // The light from everywhere around at one point (position and normal in meters): rays spread over the half of all
        // directions in front of it, more of them near the normal than at a grazing angle (as many as the light from each
        // direction counts: a surface takes light coming straight at it fully, light from the side hardly). So the average
        // of what the rays bring is the light on the surface.
        //
        // A ray that hits the front of a face brings the light of source there times the albedo of the face. A ray that
        // reaches the sky brings its light only if isSkySeen: in the first bounce. The later ones reflect again what the
        // bounce before brought, and the sky light is in it already; counting it once more would add it twice.
        glm::vec3 GatherIndirectLight(const BakeScene& scene, const BoundingVolumeHierarchy& tree,
                                      const BakedLightmap& source, bool isSkySeen, int rayCount,
                                      const glm::vec3& position, const glm::vec3& normal, float turn)
        {
            const glm::vec3 start = position + normal * RayOffset;
            const glm::vec3 skyLight = isSkySeen ? scene.sun.skyColor * scene.sun.skyIntensity : glm::vec3(0.0f);
            glm::vec3 across, up;
            CalculatePerpendiculars(normal, across, up);

            glm::vec3 sum(0.0f);
            const int count = std::max(1, rayCount);
            for (int ray = 0; ray < count; ++ray)
            {
                // A point spread over a disc of radius 1, lifted up onto the half sphere above it: the points are even on
                // the disc, so the directions are denser near the top, as many as the cosine of their angle asks.
                const glm::vec2 onDisc = SpreadOverDisc(ray, count, turn);
                const float height = std::sqrt(std::max(0.0f, 1.0f - glm::dot(onDisc, onDisc)));
                const glm::vec3 direction = across * onDisc.x + up * onDisc.y + normal * height;

                const std::optional<RayHit> hit = tree.Intersect(start, direction, SunRayLength);
                // A ray that leaves the level brings the sky only going up: below the level there is no sky, only the
                // ground the map does not have (an underside open to the void would otherwise glow).
                if (!hit.has_value())
                {
                    if (direction.y > 0.0f)
                        sum += skyLight;
                    continue;
                }
                if (tree.GetTriangles()[hit->triangle].id == SkyId)
                {
                    sum += skyLight;
                    continue;
                }

                // A face seen from behind (from inside a wall) reflects nothing.
                const std::uint32_t faceIndex = tree.GetTriangles()[hit->triangle].id;
                const World::LightmapFace& face = scene.atlas.faces[faceIndex];
                if (glm::dot(World::ConvertMapDirection(face.normal), direction) >= 0.0f)
                    continue;

                const glm::vec3 albedo =
                    faceIndex < scene.faceAlbedos.size() ? scene.faceAlbedos[faceIndex] : glm::vec3(0.5f);
                const glm::dvec3 point = ConvertToMapPosition(start + direction * hit->distance);
                sum += albedo * ReadFaceLight(face, scene.atlas.luxelSize, source[faceIndex], point);
            }
            return sum / static_cast<float>(count);
        }

        // Adds one bounce of the light from everywhere around (see GatherIndirectLight) to the luxels of one face (borders
        // included): measured at every spacing-th luxel (and the last one of every row and column) and blended between
        // them, then the border copied from the edge again.
        void AddIndirectLight(const BakeScene& scene, const BoundingVolumeHierarchy& tree, const BakedLightmap& source,
                              bool isSkySeen, int rayCount, int spacing, std::size_t faceIndex,
                              std::vector<glm::vec3>& luxels)
        {
            const World::LightmapFace& face = scene.atlas.faces[faceIndex];
            const glm::vec3 normal = glm::normalize(World::ConvertMapDirection(face.normal));
            const int border = World::LightmapBorder;
            const int width = face.size.x - 2 * border, height = face.size.y - 2 * border;
            const auto at = [&](int s, int t) -> glm::vec3&
            {
                return luxels[static_cast<std::size_t>(t + border) * static_cast<std::size_t>(face.size.x) + s + border];
            };

            // Where it is measured along each direction of the grid.
            const auto measuredAt = [spacing](int size)
            {
                std::vector<int> places;
                for (int place = 0; place < size; place += std::max(1, spacing))
                    places.push_back(place);
                if (places.back() != size - 1)
                    places.push_back(size - 1);
                return places;
            };
            const std::vector<int> columns = measuredAt(width), rows = measuredAt(height);

            std::vector<glm::vec3> measured(columns.size() * rows.size());
            for (std::size_t row = 0; row < rows.size(); ++row)
                for (std::size_t column = 0; column < columns.size(); ++column)
                {
                    const int s = columns[column], t = rows[row];
                    const glm::vec3 position =
                        World::ConvertMapPosition(World::CalculateLuxelPosition(face, scene.atlas.luxelSize, s, t));
                    const float turn = CalculateTurn(face.position.x + s, face.position.y + t);
                    measured[row * columns.size() + column] =
                        GatherIndirectLight(scene, tree, source, isSkySeen, rayCount, position, normal, turn);
                }

            // Every luxel blends the four measured places around it.
            std::size_t row = 0;
            for (int t = 0; t < height; ++t)
            {
                while (row + 2 < rows.size() && rows[row + 1] <= t)
                    ++row;
                const std::size_t nextRow = std::min(row + 1, rows.size() - 1);
                const float fy = nextRow == row ? 0.0f : static_cast<float>(t - rows[row]) / (rows[nextRow] - rows[row]);
                std::size_t column = 0;
                for (int s = 0; s < width; ++s)
                {
                    while (column + 2 < columns.size() && columns[column + 1] <= s)
                        ++column;
                    const std::size_t nextColumn = std::min(column + 1, columns.size() - 1);
                    const float fx = nextColumn == column
                                         ? 0.0f
                                         : static_cast<float>(s - columns[column]) / (columns[nextColumn] - columns[column]);
                    const auto value = [&](std::size_t r, std::size_t c) { return measured[r * columns.size() + c]; };
                    at(s, t) += glm::mix(glm::mix(value(row, column), value(row, nextColumn), fx),
                                         glm::mix(value(nextRow, column), value(nextRow, nextColumn), fx), fy);
                }
            }

            for (int t = -border; t < height + border; ++t)
                for (int s = -border; s < width + border; ++s)
                    if (s < 0 || t < 0 || s >= width || t >= height)
                        at(s, t) = at(std::clamp(s, 0, width - 1), std::clamp(t, 0, height - 1));
        }

        BakedLightmap BakeDirectFaces(const BakeScene& scene, const BakeSettings& settings,
                                      const BoundingVolumeHierarchy& tree, std::atomic<int>& facesDone,
                                      std::stop_token stop)
        {
            BakedLightmap baked(scene.atlas.faces.size());
            ForEveryFace(scene.atlas.faces.size(), facesDone, stop,
                         [&](std::size_t face) { baked[face] = BakeFace(scene, settings, tree, scene.atlas.faces[face]); });
            return baked;
        }
    }

    BakedLightmap BakeDirectLight(const BakeScene& scene, const BakeSettings& settings, std::atomic<int>& facesDone,
                                  std::stop_token stop)
    {
        PROFILE_ZONE();
        const BoundingVolumeHierarchy tree(CollectTriangles(scene));
        return BakeDirectFaces(scene, settings, tree, facesDone, stop);
    }

    BakedLightmap BakeLightmap(const BakeScene& scene, const BakeSettings& settings, std::atomic<int>& facesDone,
                               std::stop_token stop)
    {
        PROFILE_ZONE();
        const BoundingVolumeHierarchy tree(CollectTriangles(scene));

        // A bounce reads the light of other faces from the pass before, so every pass goes over all the faces before the
        // next one starts.
        BakedLightmap baked = BakeDirectFaces(scene, settings, tree, facesDone, stop);

        // What the last pass added: the light the next bounce reflects. First the direct light; then, after every bounce,
        // only that bounce (the first one with the sky light it brought in).
        BakedLightmap source = baked;
        for (int bounce = 0; bounce < settings.bounceCount && !stop.stop_requested(); ++bounce)
        {
            const bool isFirst = bounce == 0;
            const int rayCount = isFirst ? settings.indirectRayCount : settings.bounceRayCount;
            const int spacing = isFirst ? settings.indirectSpacing : settings.bounceSpacing;

            // This bounce alone, starting from black.
            BakedLightmap added(baked.size());
            for (std::size_t face = 0; face < baked.size(); ++face)
                added[face].assign(baked[face].size(), glm::vec3(0.0f));
            ForEveryFace(scene.atlas.faces.size(), facesDone, stop, [&](std::size_t face)
            {
                AddIndirectLight(scene, tree, source, isFirst, rayCount, spacing, face, added[face]);
                for (std::size_t luxel = 0; luxel < added[face].size(); ++luxel)
                    baked[face][luxel] += added[face][luxel];
            });
            source = std::move(added);
        }
        return baked;
    }

    int CountBakePasses(const BakeSettings& settings) noexcept
    {
        return 1 + std::max(0, settings.bounceCount);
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
        m_state->passCount = CountBakePasses(settings);
        m_state->startTime = std::chrono::steady_clock::now();

        // The thread gets the state by pointer: the object may move, the state does not. The stop token of the jthread is
        // passed on to the workers, so Cancel (or the destructor) ends them after the faces they are baking.
        m_thread = std::jthread([state = m_state.get(), settings](std::stop_token stop)
        {
            state->result = BakeLightmap(state->scene, settings, state->facesDone, stop);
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
        // Every face is counted once in every pass (see BakeLightmap).
        const float total =
            static_cast<float>(m_state->passCount) * static_cast<float>(m_state->scene.atlas.faces.size());
        return static_cast<float>(m_state->facesDone) / total;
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
