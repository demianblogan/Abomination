#include "World/LevelMesh.h"

#include "Core/Math/Plane.h"
#include "Core/Math/Units.h"
#include "Core/Threading/ParallelFor.h"
#include "World/BrushGeometry.h"
#include "World/MapCoordinates.h"
#include "World/TextureCoordinates.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace Abomination::World
{
    namespace
    {
        // A face of the level before it becomes vertices: its shape, its plane and the face of the map it comes from.
        struct FaceGeometry
        {
            const MapFace* face = nullptr;
            Core::ConvexPolygon polygon;
            Core::Plane mapPlane;

            // Its place in the lightmap (an index into LightmapAtlas::faces), or none: the faces of the sky have no light.
            std::optional<std::size_t> lightmapFace;
        };

        // The textures of the puddles of rain are named Puddle_A, Puddle_B... (see Tools/TextureGenerator/PuddleTextures.cs).
        constexpr std::string_view PuddleTextureName = "Puddle_";

        // The mirror of a puddle, from its face in map units.
        Renderer::PuddleMirror MakePuddleMirror(const Core::ConvexPolygon& polygon, const glm::dvec3& normal)
        {
            glm::dvec3 center(0.0);
            for (const glm::dvec3& corner : polygon)
                center += corner / static_cast<double>(polygon.size());
            double radius = 0.0;
            for (const glm::dvec3& corner : polygon)
                radius = std::max(radius, glm::distance(corner, center));
            return {.center = ConvertMapPosition(center),
                    .normal = ConvertMapDirection(normal),
                    .radius = static_cast<float>(Core::MapUnitsToMeters(radius))};
        }
    }

    LevelMesh BuildLevelMesh(const MapEntity& entity, const TextureSizeLookup& getTextureSize,
                             std::span<const FireSource> fires)
    {
        LevelMesh result;
        LevelMeshStatistics& counts = result.statistics;

        // The shapes of the faces of every brush, one polygon per face in the order of brush.faces: polygons[b][i] is the
        // shape of entity.brushes[b].faces[i]. Every brush on its own, so the brushes are shared among all cores (some
        // 30 000 brushes of the town took 0.4 s on one); clip is never drawn, only characters feel it.
        std::vector<std::vector<Core::ConvexPolygon>> brushPolygons(entity.brushes.size());
        Core::ParallelFor(entity.brushes.size(), 64, [&](std::size_t index)
        {
            if (!IsClipBrush(entity.brushes[index]))
                brushPolygons[index] = BuildBrushPolygons(entity.brushes[index]);
        });

        // First every face that will be drawn, so the lightmap can lay them all out before any vertex is made.
        std::vector<FaceGeometry> faces;
        std::vector<LightmapFaceSource> lightmapSources;
        for (std::size_t brushIndex = 0; brushIndex < entity.brushes.size(); ++brushIndex)
        {
            const MapBrush& brush = entity.brushes[brushIndex];
            // Clip is never drawn: only characters feel it.
            if (IsClipBrush(brush))
                continue;

            ++counts.brushCount;

            std::vector<Core::ConvexPolygon>& polygons = brushPolygons[brushIndex];
            for (std::size_t faceIndex = 0; faceIndex < polygons.size(); ++faceIndex)
            {
                const MapFace& face = brush.faces[faceIndex];

                // A face that does not exist (a plane that misses the brush) has no vertices; a face of nodraw is never
                // seen.
                if (polygons[faceIndex].empty() || face.textureName == NoDrawTextureName)
                    continue;

                // The normal of every vertex is the normal of the face's plane, turned into game axes. It is not
                // calculated from the vertices (the cross product of two edges): after clipping, two neighbouring vertices
                // can lie a hair apart, and such a short edge gives an inaccurate normal, or NaN when the vertices are
                // equal. The plane is exact. A face with vertices always has a plane (BuildBrushPolygons skips the rest).
                const std::optional<Core::Plane> mapPlane =
                    Core::CreatePlaneFromPoints(face.points[0], face.points[1], face.points[2]);
                if (!mapPlane.has_value())
                    continue;

                FaceGeometry geometry{.face = &face, .polygon = std::move(polygons[faceIndex]), .mapPlane = *mapPlane};
                if (face.textureName != SkyTextureName)
                {
                    geometry.lightmapFace = lightmapSources.size();
                    lightmapSources.push_back(LightmapFaceSource{.polygon = geometry.polygon,
                                                                 .normal = mapPlane->normal,
                                                                 .textureName = face.textureName,
                                                                 .luxelScale = brush.lightmapScale});
                }
                else
                {
                    result.skyPolygons.push_back(geometry.polygon);
                }
                if (face.textureName.contains(PuddleTextureName))
                    result.puddles.push_back(MakePuddleMirror(geometry.polygon, mapPlane->normal));
                faces.push_back(std::move(geometry));
                ++counts.faceCount;
            }
        }

        result.lightmap = BuildLightmapAtlas(lightmapSources);
        ChooseFaceFires(result.lightmap, fires);
        counts.lightmapLuxelSize = result.lightmap.luxelSize;
        counts.lightmapFill = static_cast<double>(result.lightmap.usedLuxelCount) / (LightmapAtlasSize * LightmapAtlasSize);

        // Texture name -> index of its part in result.parts, to find the part of a face without searching the list.
        std::unordered_map<std::string, std::size_t> partIndices;
        for (const FaceGeometry& geometry : faces)
        {
            const MapFace& face = *geometry.face;
            const glm::vec3 normal(ConvertMapPlane(geometry.mapPlane).normal);
            // The axes of the texture on the face, for normal maps: exact, from the texture axes the map stores.
            const glm::vec4 tangent = CalculateTangent(face, normal);

            // try_emplace adds the texture with the index of a new part only if it is not there yet; either way it
            // returns the entry of the texture (and whether it was just added).
            const auto [entry, isNewTexture] = partIndices.try_emplace(face.textureName, result.parts.size());
            if (isNewTexture)
                result.parts.push_back(LevelMeshPart{.textureName = face.textureName});
            Renderer::MeshData& data = result.parts[entry->second].data;

            // The vertices of the face in game coordinates. Texture and lightmap coordinates are calculated from the vertex
            // in map coordinates, the space the texture axes and the lightmap grid of the face are given in.
            const glm::ivec2 textureSize = getTextureSize(face.textureName);
            const auto firstVertex = static_cast<std::uint32_t>(data.vertices.size());

            // The fires of the face, a byte each (the list of the fires of a level is far shorter than 255).
            glm::u8vec4 faceFires(Renderer::NoFireIndex);
            if (geometry.lightmapFace.has_value())
                for (int place = 0; place < MaximumFiresPerFace; ++place)
                {
                    const int fire = result.lightmap.faces[*geometry.lightmapFace].fires[place];
                    if (fire != NoFire && fire < Renderer::NoFireIndex)
                        faceFires[place] = static_cast<std::uint8_t>(fire);
                }

            for (const glm::dvec3& polygonVertex : geometry.polygon)
            {
                glm::vec2 lightmapTexCoord(0.0f);
                if (geometry.lightmapFace.has_value())
                    lightmapTexCoord = CalculateLightmapTexCoord(result.lightmap.faces[*geometry.lightmapFace],
                                                                 result.lightmap.luxelSize, polygonVertex);
                data.vertices.push_back(Renderer::MeshVertex{
                    .position = ConvertMapPosition(polygonVertex),
                    .texCoord = CalculateTextureCoordinates(face, polygonVertex, textureSize),
                    .normal = normal,
                    .tangent = tangent,
                    .lightmapTexCoord = lightmapTexCoord,
                    .fires = faceFires,
                });
            }

            // A convex polygon is cut into triangles like a fan: vertex 0 with every pair of neighbours after it,
            // (0, 1, 2), (0, 2, 3), (0, 3, 4), ... A polygon with N vertices gives N - 2 triangles, all
            // counter-clockwise like the polygon itself.
            const auto polygonVertexCount = static_cast<std::uint32_t>(geometry.polygon.size());
            for (std::uint32_t vertex = 1; vertex + 1 < polygonVertexCount; ++vertex)
            {
                data.indices.insert(data.indices.end(), {firstVertex, firstVertex + vertex, firstVertex + vertex + 1});
                ++counts.triangleCount;
            }
        }

        return result;
    }
}
