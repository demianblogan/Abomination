#pragma once

#include "Core/Math/ConvexPolygon.h"
#include "Renderer/Lightmap.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <span>
#include <string>
#include <vector>

// The lightmap of a level: one texture holding how much light falls on every bit of every face (see
// Documentation/ARCHITECTURE.md, section 6, lightmaps). Every face is covered by a grid of luxels ("light texels", a
// luxel every LightmapLuxelSize units across the face), and all the grids are packed into one square atlas. This file only
// lays the faces out; the baker fills the luxels.
namespace Abomination::World
{
    // How far apart the luxels are on a face, in map units: 4 units is 12.5 cm, about the width of a bar of a grate.
    // Smaller gives sharper shadows and costs a bake four times as long for every halving.
    inline constexpr double LightmapLuxelSize = 4.0;

    // The width and height of the atlas in luxels (see Renderer::LightmapAtlasSize).
    inline constexpr int LightmapAtlasSize = Renderer::LightmapAtlasSize;

    // Luxels around the grid of every face, copies of its edge: a texture is read between luxels (bilinear filtering),
    // and without them a face would take in some light of the face next to it in the atlas.
    inline constexpr int LightmapBorder = 1;

    // One face in the lightmap.
    struct LightmapFace
    {
        // The face in map units (its corners, counter-clockwise seen from outside), the normal of its plane (length 1)
        // and its texture (the baker needs the color of a surface for the light it reflects).
        Core::ConvexPolygon polygon;
        glm::dvec3 normal{0.0, 0.0, 1.0};
        std::string textureName;

        // The grid of luxels on the face: the luxel (s, t) lies at origin + uAxis * s * luxelSize + vAxis * t * luxelSize.
        // uAxis and vAxis lie in the plane of the face at right angles (length 1); origin is where s and t of the corners
        // are smallest, so every corner has s and t from 0 up.
        glm::dvec3 origin{0.0};
        glm::dvec3 uAxis{1.0, 0.0, 0.0};
        glm::dvec3 vAxis{0.0, 1.0, 0.0};

        // Where the rectangle of the face lies in the atlas (its corner with the smallest x and y) and how large it is, in
        // luxels, the borders included.
        glm::ivec2 position{0};
        glm::ivec2 size{0};
    };

    struct LightmapAtlas
    {
        std::vector<LightmapFace> faces;

        // The luxel size the faces were laid out with: LightmapLuxelSize, or a multiple of it if the level did not fit.
        double luxelSize = LightmapLuxelSize;

        // How many luxels of the atlas the faces use (borders included).
        int usedLuxelCount = 0;
    };

    // A face to lay out: its polygon in map units, the normal of its plane and its texture.
    struct LightmapFaceSource
    {
        Core::ConvexPolygon polygon;
        glm::dvec3 normal{0.0, 0.0, 1.0};
        std::string textureName;
    };

    // Lays out every face (in the order given) in the atlas: a grid for each, packed in rows, the tallest first. If they do
    // not fit at LightmapLuxelSize, the luxels are made twice as far apart until they do (the level is then lit more
    // coarsely; the caller can warn about it).
    [[nodiscard]] LightmapAtlas BuildLightmapAtlas(std::span<const LightmapFaceSource> faces);

    // The coordinates in the lightmap texture (0..1) of a point of a face (map units): the luxel whose center is nearest
    // to it is read there.
    [[nodiscard]] glm::vec2 CalculateLightmapTexCoord(const LightmapFace& face, double luxelSize, const glm::dvec3& point);

    // Where the luxel (s, t) of a face lies, in map units (s and t from 0, without the border; fractions give points
    // between luxels, for rays spread over the area of a luxel). A point of the grid that falls outside the face (the grid
    // is a rectangle, the face may be a triangle) is moved to the nearest point of the face, and a little inside it: light
    // measured outside would be measured inside the wall next to it.
    [[nodiscard]] glm::dvec3 CalculateLuxelPosition(const LightmapFace& face, double luxelSize, double s, double t);
}
