#pragma once

#include "Navigation/NavMesh.h"
#include "World/MapData.h"

namespace Abomination::World
{
    // The triangles of every brush of an entity (the world), clip included, in game meters and axes: what the navmesh
    // of the level is built from. Clip counts: a clip ramp over stairs is what the dogs walk on. Sky brushes do not: they
    // are outside, where no dog goes.
    //
    // The property "_navmesh_bounds" of the entity ("x0 y0 x1 y1", map units) limits the navmesh to that rectangle
    // (see NavMeshGeometry::area); polygons wholly outside it are left out.
    [[nodiscard]] Navigation::NavMeshGeometry BuildNavMeshGeometry(const MapEntity& entity);
}
