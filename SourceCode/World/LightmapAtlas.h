#pragma once

#include "Core/Math/ConvexPolygon.h"
#include "Renderer/Light.h"
#include "Renderer/Lightmap.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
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

    // How many fires flicker on one face (see LightmapFace::fires), and the number of an empty place among them.
    inline constexpr int MaximumFiresPerFace = 4;
    inline constexpr int NoFire = -1;

    // One face in the lightmap.
    struct LightmapFace
    {
        // The face in map units (its corners, counter-clockwise seen from outside), the normal of its plane (length 1)
        // and its texture (the baker needs the color of a surface for the light it reflects).
        Core::ConvexPolygon polygon;
        glm::dvec3 normal{0.0, 0.0, 1.0};
        std::string textureName;

        // How many times further apart the luxels of this face are than those of the atlas (see
        // LightmapFaceSource::luxelScale): the luxel size of the face is luxelSize * luxelScale.
        double luxelScale = 1.0;

        // The grid of luxels on the face: the luxel (s, t) lies at origin + uAxis * s * size + vAxis * t * size, where
        // size is the luxel size of the face (see CalculateFaceLuxelSize).
        // uAxis and vAxis lie in the plane of the face at right angles (length 1); origin is where s and t of the corners
        // are smallest, so every corner has s and t from 0 up.
        glm::dvec3 origin{0.0};
        glm::dvec3 uAxis{1.0, 0.0, 0.0};
        glm::dvec3 vAxis{0.0, 1.0, 0.0};

        // Where the rectangle of the face lies in the atlas (its corner with the smallest x and y) and how large it is, in
        // luxels, the borders included.
        glm::ivec2 position{0};
        glm::ivec2 size{0};

        // The fires whose light flickers on the face (see ChooseFaceFires): their indices in the list of the fires of the
        // level, the strongest first, NoFire for an empty place. The baker keeps the light of each of them on every luxel
        // apart (see Baking::BakedFires); the vertices of the face carry them, so the shader knows whose flicker to add.
        std::array<int, MaximumFiresPerFace> fires{NoFire, NoFire, NoFire, NoFire};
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

        // How many times further apart its luxels are (see MapBrush::lightmapScale): 1 for walls and floors close to the
        // eye, 8 (a luxel a meter) for the wide ground of the town and the hills, which would not fit into the atlas
        // at 12.5 cm and needs no sharper shadows.
        double luxelScale = 1.0;
    };

    // The luxel size of a face, in map units: the luxel size of the atlas times the scale of the face.
    [[nodiscard]] double CalculateFaceLuxelSize(const LightmapFace& face, double luxelSize);

    // Lays out every face (in the order given) in the atlas: a grid for each, packed in rows, the tallest first. If they do
    // not fit at LightmapLuxelSize, the luxels are made twice as far apart until they do (the level is then lit more
    // coarsely; the caller can warn about it).
    [[nodiscard]] LightmapAtlas BuildLightmapAtlas(std::span<const LightmapFaceSource> faces);

    // The coordinates in the lightmap texture (0..1) of a point of a face (map units): the luxel whose center is nearest
    // to it is read there. luxelSize is that of the atlas; the scale of the face is applied here, as in
    // CalculateLuxelPosition.
    [[nodiscard]] glm::vec2 CalculateLightmapTexCoord(const LightmapFace& face, double luxelSize, const glm::dvec3& point);

    // Where the luxel (s, t) of a face lies, in map units (s and t from 0, without the border; fractions give points
    // between luxels, for rays spread over the area of a luxel). A point of the grid that falls outside the face (the grid
    // is a rectangle, the face may be a triangle) is moved to the nearest point of the face, and a little inside it: light
    // measured outside would be measured inside the wall next to it.
    [[nodiscard]] glm::dvec3 CalculateLuxelPosition(const LightmapFace& face, double luxelSize, double s, double t);

    // A fire of the level (the light of a torch, a brazier, a candle, a lantern): its light flickers in the game (see
    // Renderer::Flicker), and the light it gives the faces around flickers with it. Where it burns at its steady light,
    // in game coordinates (meters), and that light.
    struct FireSource
    {
        glm::vec3 position{0.0f};
        Renderer::Light light;
    };

    // Chooses the fires of every face (see LightmapFace::fires) out of fires, the fires of the level: the strongest
    // MaximumFiresPerFace that reach it, by how strongly each would light the middle of every luxel if nothing stood in
    // the way (its intensity, the brightness of its color, the distance and the angle). No rays: what stands in the way is
    // found by the bake, and a fire hidden from a face just keeps 0 on all its luxels. A face that more fires reach
    // flickers only with the strongest. The same fires give the same choice, so the level and the baker agree.
    void ChooseFaceFires(LightmapAtlas& atlas, std::span<const FireSource> fires);
}
