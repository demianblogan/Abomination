# Makes the props of the streets of the town of Episode 1: a barrel (standing and lying), a crate and a stack of crates,
# sacks, a woodpile, a broken cart, a well, a bench, a piece of fence and a bucket.
# Low-poly like the props of Quake, textured from one pixel atlas of 64x64 texels made here, as the light sources are
# (see MakeLightSources.py): sixteen tiles of 16x16, one per material (wood, dark wood, iron, burlap, stone, rope, bark,
# the end grain of a log, dark water). Every face takes the whole of its tile. The atlas has color, normal (from a height
# made with the color) and roughness with metalness.
#
# The front of a model is glTF +Z, which Blender exports from its -Y. Every model is moved to have the middle of its box
# at its origin (the game places a model so, see Renderer::ModelStore), and the script prints half its box in map units,
# for Tools/LevelBuilder/StreetProps.cs.
#
# Run from the repository root:
#   blender -b --python Tools/Blender/MakeStreetProps.py -- [--install]
# Writes the models (Barrel.glb, ...) to Build/StreetProps, to be looked at first, or with --install to
# Assets/Models/Props; and a preview of them, Build/StreetPropsPreview.png.

import math
import os
import random
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

ROOT = os.getcwd()
ARGUMENTS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUTPUT = (os.path.join(ROOT, "Assets", "Models", "Props") if "--install" in ARGUMENTS
          else os.path.join(ROOT, "Build", "StreetProps"))
PREVIEW = os.path.join(ROOT, "Build", "StreetPropsPreview.png")

ATLAS_SIZE = 64
TILE_SIZE = 16

# Where every material lies in the atlas: (column, row) of its tile, rows counted from the top of the image.
WOOD = (0, 0)
WOOD_DARK = (1, 0)
IRON = (2, 0)
BURLAP = (3, 0)
STONE = (0, 1)
ROPE = (1, 1)
BARK = (2, 1)
END_GRAIN = (3, 1)
WATER = (0, 2)
PLANKS = (1, 2)

# Per tile: base color (sRGB 0..1), how much the brightness varies, roughness, metalness, and how deep its relief is.
# The colors are those of the town: grey weathered wood, greenish grey stone, dull burlap.
TILES = {
    WOOD: dict(color=(0.36, 0.3, 0.22), noise=0.25, roughness=0.85, metal=0.0, relief=2.0),
    WOOD_DARK: dict(color=(0.2, 0.16, 0.12), noise=0.25, roughness=0.85, metal=0.0, relief=2.0),
    IRON: dict(color=(0.2, 0.19, 0.18), noise=0.25, roughness=0.6, metal=0.8, relief=1.0),
    BURLAP: dict(color=(0.42, 0.37, 0.27), noise=0.2, roughness=0.95, metal=0.0, relief=1.5),
    STONE: dict(color=(0.33, 0.34, 0.31), noise=0.3, roughness=0.9, metal=0.0, relief=2.5),
    ROPE: dict(color=(0.38, 0.32, 0.22), noise=0.3, roughness=0.95, metal=0.0, relief=2.0),
    BARK: dict(color=(0.22, 0.19, 0.15), noise=0.4, roughness=0.95, metal=0.0, relief=3.0),
    END_GRAIN: dict(color=(0.5, 0.42, 0.3), noise=0.2, roughness=0.9, metal=0.0, relief=1.0),
    WATER: dict(color=(0.04, 0.05, 0.045), noise=0.1, roughness=0.1, metal=0.0, relief=0.2),
    PLANKS: dict(color=(0.32, 0.29, 0.24), noise=0.3, roughness=0.9, metal=0.0, relief=2.0),
}

rng = np.random.default_rng(31)


# --- The atlas ---------------------------------------------------------------------------------------------------------

def tile_pattern(key, size):
    """The brightness pattern of a tile (1 around its color): grain for wood, weave for burlap, rings for end grain."""
    y, x = np.mgrid[0:size, 0:size]
    pattern = rng.normal(0.0, 1.0, (size, size))
    if key in (WOOD, WOOD_DARK, BARK):
        # Grain along the length (the columns): one random value per column, smeared down.
        pattern = 0.4 * pattern + np.repeat(rng.normal(0.0, 1.0, (1, size)), size, axis=0)
    elif key == PLANKS:
        # Boards side by side: grain, and a dark gap every 4 texels.
        pattern = 0.4 * pattern + np.repeat(rng.normal(0.0, 1.0, (1, size)), size, axis=0)
        pattern = np.where(x % 4 == 0, -2.5, pattern)
    elif key in (BURLAP, ROPE):
        # A weave: a checker of one texel, plus the fine noise.
        pattern = 0.5 * pattern + np.where((x + y) % 2 == 0, 0.8, -0.8)
    elif key == STONE:
        # Blotches: a coarse 4x4 noise blown up, plus the fine noise.
        pattern = 0.5 * pattern + np.kron(rng.normal(0.0, 1.0, (size // 4, size // 4)), np.ones((4, 4)))
    elif key == END_GRAIN:
        # Year rings round the middle, the bark dark at the edge.
        radius = np.sqrt((x - size / 2 + 0.5) ** 2 + (y - size / 2 + 0.5) ** 2)
        pattern = 0.3 * pattern + np.cos(radius * 1.6) + np.where(radius > size / 2 - 1.5, -3.0, 0.0)
    return pattern / max(np.abs(pattern).max(), 1e-6)


def make_atlas():
    """Color, normal and metal-roughness images of the atlas, as float RGBA arrays with the top row first."""
    color = np.zeros((ATLAS_SIZE, ATLAS_SIZE, 4), np.float32)
    normal = np.zeros_like(color)
    metal_roughness = np.zeros_like(color)
    color[..., 3] = normal[..., 3] = metal_roughness[..., 3] = 1.0
    normal[..., :3] = (0.5, 0.5, 1.0)
    for key, tile in TILES.items():
        column, row = key
        rows = slice(row * TILE_SIZE, (row + 1) * TILE_SIZE)
        columns = slice(column * TILE_SIZE, (column + 1) * TILE_SIZE)
        pattern = tile_pattern(key, TILE_SIZE)
        color[rows, columns, :3] = np.clip(np.array(tile["color"]) * (1.0 + tile["noise"] * pattern)[..., None], 0, 1)
        # The relief: bright is high; its slopes tilt the normal (x to the right, y up the image).
        height = pattern * tile["relief"] * 0.15
        slope_x = (np.roll(height, -1, axis=1) - np.roll(height, 1, axis=1)) * 0.5
        slope_y = -(np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)) * 0.5
        n = np.stack([-slope_x, -slope_y, np.ones_like(height)], axis=-1)
        n /= np.linalg.norm(n, axis=-1, keepdims=True)
        normal[rows, columns, :3] = n * 0.5 + 0.5
        # glTF: green roughness, blue metalness. Rough where it is dark (dirt in the dents).
        metal_roughness[rows, columns, 1] = np.clip(tile["roughness"] - 0.1 * pattern, 0.0, 1.0)
        metal_roughness[rows, columns, 2] = tile["metal"]
    return color, normal, metal_roughness


def make_image(name, pixels, is_data):
    # The color space first: changing it later makes Blender generate the image again, black.
    image = bpy.data.images.new(name, ATLAS_SIZE, ATLAS_SIZE, alpha=False, is_data=is_data)
    # Blender stores pixels from the bottom row up.
    image.pixels.foreach_set(np.ascontiguousarray(np.flipud(pixels), dtype=np.float32).ravel())
    image.update()
    image.pack()
    return image


def make_material():
    color, normal, metal_roughness = make_atlas()
    material = bpy.data.materials.new("StreetProps")
    material.use_nodes = True
    nodes = material.node_tree.nodes
    links = material.node_tree.links
    shader = nodes["Principled BSDF"]

    def texture(image):
        node = nodes.new("ShaderNodeTexImage")
        node.image = image
        node.interpolation = "Closest"
        return node

    links.new(texture(make_image("StreetProps", color, False)).outputs["Color"], shader.inputs["Base Color"])
    # One image for both, as glTF stores them: the exporter keeps it as it is.
    separate = nodes.new("ShaderNodeSeparateColor")
    links.new(texture(make_image("StreetProps_MetalRough", metal_roughness, True)).outputs["Color"],
              separate.inputs["Color"])
    links.new(separate.outputs["Green"], shader.inputs["Roughness"])
    links.new(separate.outputs["Blue"], shader.inputs["Metallic"])
    normal_map = nodes.new("ShaderNodeNormalMap")
    links.new(texture(make_image("StreetProps_Normal", normal, True)).outputs["Color"], normal_map.inputs["Color"])
    links.new(normal_map.outputs["Normal"], shader.inputs["Normal"])
    return material


# --- Geometry ------------------------------------------------------------------------------------------------------------

def map_tile_uvs(obj, tile, cap_tile=None):
    """Every face of obj takes the whole tile: its corners are laid flat along the two axes its normal leans least on,
    and stretched to the tile, half a texel inside its edges. With cap_tile, the faces facing along the local axis of the
    part (the ends of a log, the lid of a barrel: marked by the caller) take that tile instead."""
    mesh = obj.data
    uv_layer = mesh.uv_layers.new(name="UVMap")
    caps = obj.get("caps", [])
    for polygon in mesh.polygons:
        column, row = cap_tile if cap_tile is not None and polygon.index in caps else tile
        inset = 0.5 / ATLAS_SIZE
        u0 = column * TILE_SIZE / ATLAS_SIZE + inset
        u1 = (column + 1) * TILE_SIZE / ATLAS_SIZE - inset
        v1 = 1.0 - row * TILE_SIZE / ATLAS_SIZE - inset
        v0 = 1.0 - (row + 1) * TILE_SIZE / ATLAS_SIZE + inset
        axis = max(range(3), key=lambda index: abs(polygon.normal[index]))
        a, b = [index for index in range(3) if index != axis]
        points = [(mesh.vertices[mesh.loops[loop].vertex_index].co[a],
                   mesh.vertices[mesh.loops[loop].vertex_index].co[b]) for loop in polygon.loop_indices]
        low = [min(p[i] for p in points) for i in range(2)]
        high = [max(p[i] for p in points) for i in range(2)]
        for loop, point in zip(polygon.loop_indices, points):
            s = [(point[i] - low[i]) / max(high[i] - low[i], 1e-6) for i in range(2)]
            uv_layer.data[loop].uv = (u0 + s[0] * (u1 - u0), v0 + s[1] * (v1 - v0))


def part(bm, tile, material, cap_tile=None, caps=()):
    mesh = bpy.data.meshes.new("Part")
    bm.to_mesh(mesh)
    bm.free()
    mesh.materials.append(material)
    obj = bpy.data.objects.new("Part", mesh)
    bpy.context.collection.objects.link(obj)
    obj["caps"] = list(caps)
    map_tile_uvs(obj, tile, cap_tile)
    return obj


def box(center, size, tile, material, rotation=Matrix.Identity(4)):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.transform(bm, matrix=Matrix.Translation(center) @ rotation @ Matrix.Diagonal((*size, 1.0)),
                        verts=bm.verts)
    return part(bm, tile, material)


def cylinder_between(start, end, radius_start, radius_end, segments, tile, material, cap_tile=None):
    """A cylinder (or a cone) from start to end, closed at both ends; the ends take cap_tile if given."""
    start, end = Vector(start), Vector(end)
    axis = end - start
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=segments, radius1=radius_start, radius2=radius_end,
                          depth=axis.length)
    caps = [face.index for face in bm.faces if abs(face.normal.z) > 0.99]
    # create_cone makes it along +Z, centered: turned onto the axis and moved to its middle.
    rotation = Vector((0.0, 0.0, 1.0)).rotation_difference(axis.normalized()).to_matrix().to_4x4()
    bmesh.ops.transform(bm, matrix=Matrix.Translation((start + end) / 2.0) @ rotation, verts=bm.verts)
    return part(bm, tile, material, cap_tile, caps)


def join(name, parts):
    bpy.ops.object.select_all(action="DESELECT")
    for obj in parts:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    obj = bpy.context.object
    obj.name = name
    obj.data.name = name
    # The middle of the box at the origin (see the top of the file).
    corners = [vertex.co for vertex in obj.data.vertices]
    low = Vector([min(corner[axis] for corner in corners) for axis in range(3)])
    high = Vector([max(corner[axis] for corner in corners) for axis in range(3)])
    obj.data.transform(Matrix.Translation(-(low + high) / 2.0))
    half = (high - low) / 2.0 * 32.0
    triangles = sum(len(polygon.vertices) - 2 for polygon in obj.data.polygons)
    print(f"PROP {name}: half box {half.x:.1f} x {half.y:.1f} x {half.z:.1f} units (Blender X, Y, Z), {triangles} triangles")
    return obj


# --- The props (meters, Blender: Z up, the front -Y) ---------------------------------------------------------------------

def barrel_parts(material, base=Vector((0, 0, 0)), rotation=Matrix.Identity(4)):
    """A barrel 0.9 m tall, bulging in the middle: staves in three rings, three iron hoops, a lid of end grain."""
    def at(point):
        return base + rotation.to_3x3() @ Vector(point)
    parts = [cylinder_between(at((0, 0, 0.0)), at((0, 0, 0.3)), 0.25, 0.3, 12, WOOD, material, END_GRAIN),
             cylinder_between(at((0, 0, 0.3)), at((0, 0, 0.6)), 0.3, 0.3, 12, WOOD, material),
             cylinder_between(at((0, 0, 0.6)), at((0, 0, 0.9)), 0.3, 0.25, 12, WOOD, material, END_GRAIN)]
    for z, radius in ((0.08, 0.267), (0.45, 0.306), (0.82, 0.267)):
        parts.append(cylinder_between(at((0, 0, z - 0.025)), at((0, 0, z + 0.025)), radius, radius, 12, IRON, material))
    return parts


def make_barrel(material):
    return join("Barrel", barrel_parts(material))


def make_barrel_lying(material):
    """The barrel on its side, along X, its staves on the ground."""
    rotation = Matrix.Rotation(math.radians(90), 4, "Y")
    return join("BarrelLying", barrel_parts(material, Vector((-0.45, 0, 0.3)), rotation))


def crate_parts(material, center, size=0.7, turn=0.0):
    """A crate of planks with a frame of dark wood along its edges."""
    rotation = Matrix.Rotation(turn, 4, "Z")
    center = Vector(center)
    parts = [box(center, (size, size, size), PLANKS, material, rotation)]
    half, beam = size / 2.0, 0.06
    edge = half - beam / 2 + 0.01
    for sx in (-1, 1):
        for sy in (-1, 1):
            parts.append(box(center + rotation.to_3x3() @ Vector((sx * edge, sy * edge, 0)),
                             (beam, beam, size + 0.02), WOOD_DARK, material, rotation))
    for sz in (-1, 1):
        for sx in (-1, 1):
            parts.append(box(center + rotation.to_3x3() @ Vector((sx * edge, 0, sz * edge)),
                             (beam, size + 0.02, beam), WOOD_DARK, material, rotation))
    return parts


def make_crate(material):
    return join("Crate", crate_parts(material, (0, 0, 0.35)))


def make_crates(material):
    """Three crates: two side by side and one on top, turned a little."""
    parts = crate_parts(material, (-0.38, 0, 0.35)) + crate_parts(material, (0.4, 0.05, 0.3), 0.6, 0.2)
    parts += crate_parts(material, (-0.3, 0.02, 1.0), 0.6, -0.15)
    return join("Crates", parts)


def sack(material, center, size, turn):
    """A sack: a box with its corners pulled in and its top tied, lumpy."""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.subdivide_edges(bm, edges=bm.edges[:], cuts=1, use_grid_fill=True)
    for vertex in bm.verts:
        co = vertex.co
        # Rounder: every point pulled towards a sphere, the top narrower like a tied neck.
        co *= 0.6 + 0.4 / max(co.length * 2.0, 0.5)
        if co.z > 0.3:
            co.x *= 0.6
            co.y *= 0.6
        co += Vector((random.uniform(-0.03, 0.03), random.uniform(-0.03, 0.03), random.uniform(-0.03, 0.03)))
    bmesh.ops.transform(bm, matrix=Matrix.Translation(center) @ Matrix.Rotation(turn, 4, "Z") @
                        Matrix.Diagonal((*size, 1.0)), verts=bm.verts)
    return part(bm, BURLAP, material)


def make_sacks(material):
    random.seed(41)
    parts = [sack(material, (-0.3, 0, 0.28), (0.5, 0.4, 0.6), 0.2), sack(material, (0.25, 0.05, 0.26), (0.5, 0.4, 0.55), -0.3),
             sack(material, (-0.05, 0.05, 0.68), (0.55, 0.38, 0.35), 1.4)]
    return join("Sacks", parts)


def make_woodpile(material):
    """Split logs stacked between two pairs of stakes, 1.6 m long and 1 m high, under a slanted board roof."""
    random.seed(43)
    parts = []
    for row in range(4):
        count = 7 - row % 2
        for index in range(count):
            x = -0.66 + index * 0.22 + (0.11 if row % 2 else 0.0)
            z = 0.12 + row * 0.2
            y = random.uniform(-0.04, 0.04)
            parts.append(cylinder_between((x, -0.25 + y, z), (x, 0.25 + y, z), 0.1, 0.1, 6, BARK, material, END_GRAIN))
    for x in (-0.84, 0.84):
        for y in (-0.2, 0.2):
            parts.append(box((x, y, 0.55), (0.06, 0.06, 1.1), WOOD_DARK, material))
    parts.append(box((0, 0.05, 1.15), (1.85, 0.7, 0.04), PLANKS, material, Matrix.Rotation(math.radians(-12), 4, "X")))
    return join("Woodpile", parts)


def wheel(material, center, radius, tilt=Matrix.Identity(4)):
    """A wooden wheel with an iron tyre, in the plane of X and Z, turned by tilt about its middle."""
    center = Vector(center)
    to = tilt.to_3x3()
    parts = []
    rim_segments = 10
    for index in range(rim_segments):
        a0, a1 = 2 * math.pi * index / rim_segments, 2 * math.pi * (index + 1) / rim_segments
        p0 = center + to @ Vector((math.cos(a0) * radius, 0, math.sin(a0) * radius))
        p1 = center + to @ Vector((math.cos(a1) * radius, 0, math.sin(a1) * radius))
        parts.append(cylinder_between(p0, p1, 0.045, 0.045, 4, IRON if index % 2 else WOOD_DARK, material))
    for index in range(6):
        a = math.pi * index / 3
        parts.append(cylinder_between(center, center + to @ Vector((math.cos(a) * radius, 0, math.sin(a) * radius)),
                                      0.022, 0.022, 4, WOOD_DARK, material))
    parts.append(cylinder_between(center + to @ Vector((0, -0.08, 0)), center + to @ Vector((0, 0.08, 0)), 0.07, 0.07, 8,
                                  WOOD_DARK, material, END_GRAIN))
    return parts


def make_cart(material):
    """A two-wheeled cart left broken: its bed tipped onto the ground at the front where a wheel came off, the wheel
    leaning against it, its shafts on the ground."""
    tip = Matrix.Rotation(math.radians(-9), 4, "X") @ Matrix.Rotation(math.radians(6), 4, "Y")
    to = tip.to_3x3()
    origin = Vector((0, 0, 0.62))
    parts = [box(origin, (1.2, 1.9, 0.06), PLANKS, material, tip)]
    for sx in (-1, 1):
        parts.append(box(origin + to @ Vector((sx * 0.6, 0, 0.2)), (0.05, 1.9, 0.36), PLANKS, material, tip))
    parts.append(box(origin + to @ Vector((0, 0.95, 0.2)), (1.2, 0.05, 0.36), PLANKS, material, tip))
    # The axle under the bed, the wheel still on it at +X, the other leaning against the side at -X.
    parts.append(cylinder_between(origin + to @ Vector((-0.7, 0.2, -0.1)), origin + to @ Vector((0.75, 0.2, -0.1)), 0.04,
                                  0.04, 6, WOOD_DARK, material))
    parts += wheel(material, origin + to @ Vector((0.78, 0.2, -0.1)) - Vector((0, 0, 0.0)), 0.48,
                   Matrix.Rotation(math.radians(90), 4, "Z"))
    parts += wheel(material, Vector((-1.0, 0.5, 0.46)), 0.48,
                   Matrix.Rotation(math.radians(90), 4, "Z") @ Matrix.Rotation(math.radians(-18), 4, "X"))
    # The shafts from the front of the bed down to the ground before it.
    for sx in (-0.45, 0.45):
        parts.append(cylinder_between(origin + to @ Vector((sx, -0.95, -0.03)), Vector((sx * 1.1, -2.0, 0.05)), 0.04, 0.035,
                                      6, WOOD, material))
    return join("Cart", parts)


def make_well(material):
    """A round well of stones, 1.4 m across: a ring of blocks in two courses, dark water down inside, two posts with a
    beam and a rope winding over it, a bucket hanging, a little roof of boards."""
    random.seed(47)
    parts = []
    for course in range(2):
        for index in range(10):
            a = 2 * math.pi * (index + course * 0.5) / 10
            center = Vector((math.cos(a) * 0.62, math.sin(a) * 0.62, 0.2 + course * 0.4))
            parts.append(box(center, (0.2 + random.uniform(-0.02, 0.02), 0.42, 0.38), STONE, material,
                             Matrix.Rotation(a, 4, "Z")))
    parts.append(cylinder_between((0, 0, 0.3), (0, 0, 0.32), 0.52, 0.52, 10, WATER, material, WATER))
    for x in (-0.7, 0.7):
        parts.append(box((x, 0, 1.15), (0.1, 0.1, 1.5), WOOD_DARK, material))
    parts.append(cylinder_between((-0.75, 0, 1.6), (0.75, 0, 1.6), 0.06, 0.06, 8, WOOD, material, END_GRAIN))
    parts.append(cylinder_between((-0.25, 0, 1.6), (0.25, 0, 1.6), 0.085, 0.085, 8, ROPE, material))
    parts.append(cylinder_between((0.1, 0, 1.55), (0.1, 0, 1.0), 0.012, 0.012, 4, ROPE, material))
    parts += bucket_parts(material, Vector((0.1, 0, 0.72)))
    for sy in (-1, 1):
        parts.append(box((0, sy * 0.4, 2.02), (1.7, 0.9, 0.04), PLANKS, material,
                         Matrix.Rotation(math.radians(sy * 32), 4, "X")))
    return join("Well", parts)


def bucket_parts(material, base):
    base = Vector(base)
    return [cylinder_between(base, base + Vector((0, 0, 0.28)), 0.13, 0.16, 8, WOOD, material, WOOD_DARK),
            cylinder_between(base + Vector((0, 0, 0.05)), base + Vector((0, 0, 0.08)), 0.14, 0.14, 8, IRON, material),
            cylinder_between(base + Vector((0, 0, 0.21)), base + Vector((0, 0, 0.24)), 0.155, 0.155, 8, IRON, material),
            cylinder_between(base + Vector((-0.16, 0, 0.28)), base + Vector((0, 0, 0.4)), 0.01, 0.01, 4, IRON, material),
            cylinder_between(base + Vector((0, 0, 0.4)), base + Vector((0.16, 0, 0.28)), 0.01, 0.01, 4, IRON, material)]


def make_bucket(material):
    return join("Bucket", bucket_parts(material, (0, 0, 0)))


def make_bench(material):
    """A plain bench of a thick board on four splayed legs, 1.4 m long."""
    parts = [box((0, 0, 0.45), (1.4, 0.3, 0.06), WOOD, material)]
    for sx in (-0.55, 0.55):
        for sy in (-0.1, 0.1):
            parts.append(cylinder_between((sx * 1.05, sy * 1.6, 0.0), (sx, sy, 0.43), 0.03, 0.03, 5, WOOD_DARK, material))
    return join("Bench", parts)


def make_fence(material):
    """A piece of fence 2.4 m long: three posts, two rails, and upright pales, a few missing or leaning."""
    random.seed(53)
    parts = []
    for x in (-1.15, 0.0, 1.15):
        parts.append(box((x, 0, 0.6), (0.1, 0.1, 1.2), WOOD_DARK, material))
    for z in (0.35, 0.9):
        parts.append(box((0, 0.07, z), (2.4, 0.05, 0.08), WOOD, material))
    x = -1.05
    while x < 1.1:
        if random.random() > 0.15:
            lean = Matrix.Rotation(math.radians(random.uniform(-6, 6)), 4, "Y")
            height = random.uniform(1.0, 1.15)
            parts.append(box((x, 0.11, height / 2), (0.1, 0.025, height), PLANKS, material, lean))
        x += 0.15
    return join("Fence", parts)


# --- Export and preview ---------------------------------------------------------------------------------------------

def export(obj):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    path = os.path.join(OUTPUT, obj.name + ".glb")
    bpy.ops.export_scene.gltf(filepath=path, use_selection=True, export_format="GLB", export_yup=True,
                              export_apply=True, export_animations=False)


def render_preview(models):
    """All of them in two rows, seen from the front and a little above."""
    scene = bpy.context.scene
    bpy.ops.object.camera_add(location=(0.0, -9.5, 4.2))
    camera = bpy.context.object
    camera.rotation_euler = (math.radians(68), 0.0, 0.0)
    camera.data.lens = 32
    scene.camera = camera
    bpy.ops.object.light_add(type="SUN", location=(1, -1, 2))
    bpy.context.object.data.energy = 3.0
    bpy.context.object.rotation_euler = (math.radians(45), math.radians(15), math.radians(-30))
    world = bpy.data.worlds.new("World")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.08, 0.09, 0.085, 1.0)
    scene.world = world
    scene.render.engine = "BLENDER_EEVEE"
    scene.render.resolution_x = 1600
    scene.render.resolution_y = 900
    back = [m for m in models if m.name in ("Cart", "Well", "Woodpile", "Fence", "Crates")]
    front = [m for m in models if m not in back]
    for row, (items, y, step) in enumerate(((back, 2.5, 2.6), (front, -1.0, 1.3))):
        for index, obj in enumerate(items):
            half_height = max(vertex.co.z for vertex in obj.data.vertices)
            obj.location = ((index - (len(items) - 1) / 2.0) * step, y, half_height)
            obj.rotation_euler = (0.0, 0.0, math.radians(-20))
    scene.render.filepath = PREVIEW
    bpy.ops.render.render(write_still=True)


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    os.makedirs(OUTPUT, exist_ok=True)
    material = make_material()
    builders = [make_barrel, make_barrel_lying, make_crate, make_crates, make_sacks, make_woodpile, make_cart, make_well,
                make_bench, make_fence, make_bucket]
    models = [build(material) for build in builders]
    for model in models:
        export(model)
    render_preview(models)


main()
