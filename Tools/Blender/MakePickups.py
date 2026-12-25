# Makes the things to pick up (see Gameplay/Pickups/PickupKinds.cpp). Health: a healer's box with a cross (+100), a bottle
# of red brew (+50), a bitten slice of bread (+25). Two large shells of a shotgun, and an old letter
# unfolded. (The armor: MakeArmor.py.)
# Low-poly like the things of Quake, textured from one pixel atlas of 256x256 texels made here: tiles of 32x32,
# each a small picture (planks, planks with the cross, iron with rivets...). The box is dirty and worn;
# the glass and the brass are clean and smooth, for only what is smooth reflects the world in the game. The
# atlas has color, normal (from a height made with the color) and roughness with metalness.
#
# The front of a model is glTF +Z, which Blender exports from its -Y. Every model has the middle of its box at its origin
# (the game places a model so, see Renderer::ModelStore).
#
# Run from the repository root:
#   blender -b --python Tools/Blender/MakePickups.py -- [--install]
# Writes the models (HealthLarge.glb, ...) to Build/Pickups, to be looked at first, or with --install to
# Assets/Models/Pickups. A picture of them all: ShowPickups.py.

import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

ROOT = os.getcwd()
ARGUMENTS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUTPUT = (os.path.join(ROOT, "Assets", "Models", "Pickups") if "--install" in ARGUMENTS
          else os.path.join(ROOT, "Build", "Pickups"))

TILE = 32
TILES_PER_ROW = 8
TILE_ROWS = 8
ATLAS_SIZE = (TILE_ROWS * TILE, TILES_PER_ROW * TILE)  # Rows and columns of texels.

rng = np.random.default_rng(77)


# --- The tiles -----------------------------------------------------------------------------------------------------------
# Every painter returns the color (sRGB 0..1), the height (about -1..1), the roughness and the metalness of its tile, the
# top row first.

Y, X = np.mgrid[0:TILE, 0:TILE]


def noise(cells):
    """Blotches: random values of a cells x cells grid, blown up to the tile."""
    grid = rng.normal(0.0, 1.0, (cells, cells))
    return np.kron(grid, np.ones((TILE // cells, TILE // cells)))


def edge_dirt(width=3.0):
    """1 in the middle of the tile, down to 0 at its edges, ragged."""
    distance = np.minimum.reduce([X, Y, TILE - 1 - X, TILE - 1 - Y]) + rng.normal(0.0, 0.8, (TILE, TILE))
    return np.clip((distance + 1.0) / width, 0.0, 1.0)


def paint(color, brightness):
    return np.clip(np.array(color)[None, None, :] * brightness[..., None], 0.0, 1.0)


def blend(below, above, mask):
    return below * (1.0 - mask[..., None]) + above * mask[..., None]


def planks(color, count, dirt=0.45):
    """Boards lying across the tile: the grain along them, dark gaps between, dirt at the edges."""
    board = TILE // count
    grain = np.repeat(rng.normal(0.0, 1.0, (TILE, 1)), TILE, axis=1) * 0.09
    grain += np.kron(rng.normal(0.0, 1.0, (TILE, 8)), np.ones((1, 4))) * 0.05
    shade = np.repeat(rng.normal(0.0, 0.08, count), board)[:, None]
    brightness = 1.0 + grain + shade + rng.normal(0.0, 0.03, (TILE, TILE))
    gap = Y % board == 0
    brightness = np.where(gap, 0.3, np.where(Y % board == 1, brightness * 1.12, brightness))
    brightness *= 1.0 - dirt * (1.0 - edge_dirt(5.0))
    height = np.where(gap, -1.0, 0.4 + grain * 2.0)
    return paint(color, brightness), height, np.full((TILE, TILE), 0.88), np.zeros((TILE, TILE))


def cross_planks(color, count):
    """The boards with the cross of the healers in old red paint: its arms widen outwards, the paint is flaked."""
    base, height, roughness, metal = planks(color, count)
    # The tile lies on sides a little wider than high, so the cross is painted as much narrower.
    dx, dy = np.abs(X - 15.5) * 1.08, np.abs(Y - 15.5)
    arm = 10.5
    upright = (dx < 2.8 + dy * 0.2) & (dy < arm)
    across = (dy < 2.8 + dx * 0.2) & (dx < arm)
    cross = upright | across
    outline = np.zeros_like(cross)
    for sy, sx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
        outline |= np.roll(cross, (sy, sx), (0, 1))
    outline &= ~cross
    # A pale ground round the cross, nearly rubbed off, so the red reads on the wood.
    ground = np.clip(1.0 - np.maximum(dx / 1.08, dy) / 15.0, 0.0, 1.0) > 0.09
    worn = (noise(16) * 0.6 + rng.normal(0.0, 0.6, (TILE, TILE))) < 0.7
    result = blend(base, paint((0.47, 0.43, 0.32), 0.9 + 0.08 * noise(8)), 0.75 * (ground & worn))
    result = np.where((outline & worn)[..., None], result * 0.45, result)
    red = paint((0.42, 0.045, 0.03), 1.0 + 0.08 * noise(16) + rng.normal(0.0, 0.05, (TILE, TILE)))
    flaked = rng.random((TILE, TILE)) < 0.04
    result = blend(result, red, 0.94 * (cross & ~flaked))
    result = np.where((height < -0.9)[..., None], result * 0.45, result)
    return result, height, roughness, metal


def iron(color=(0.20, 0.19, 0.175), rivets=True):
    """Beaten iron, rust at the edges; rivets in the corners."""
    dirt = edge_dirt(4.0)
    brightness = 1.0 + 0.13 * noise(8) + rng.normal(0.0, 0.06, (TILE, TILE))
    result = paint(color, brightness)
    rust = np.clip(1.0 - dirt + 0.25 * noise(8), 0.0, 1.0)
    result = blend(result, paint((0.24, 0.12, 0.06), brightness), 0.75 * rust)
    height = 0.25 * noise(8)
    if rivets:
        for cy in (6, 25):
            for cx in (6, 25):
                radius = np.sqrt((X - cx) ** 2 + (Y - cy) ** 2)
                head = radius < 2.6
                result = np.where(head[..., None], result * 1.0 + 0.10 * (cy + cx - X - Y + 3)[..., None] / 6.0, result)
                result = np.where(((radius >= 2.6) & (radius < 3.6))[..., None], result * 0.45, result)
                height = np.where(head, 1.5, height)
    return np.clip(result, 0, 1), height, 0.55 + 0.35 * rust, 0.8 * (1.0 - rust)


def glass_lights(result):
    """The light of a window in the glass, painted, for it is seen in any light: a tall pane with a bar across, brighter at
    its top, and a thin line on the other side."""
    for left, right, top, bottom, strength in ((5, 8, 5, 21, 0.75), (9, 10, 7, 18, 0.35), (22, 22, 8, 25, 0.45)):
        light = (X >= left) & (X <= right) & (Y >= top) & (Y <= bottom) & (Y != 13)
        fade = strength * (1.0 - 0.45 * (Y - top) / (bottom - top))
        result = np.where(light[..., None], result * (1.0 - fade)[..., None] + fade[..., None] * np.array((1.0, 0.93, 0.86)),
                          result)
    return np.clip(result, 0, 1)


def brew():
    """The red brew behind thick glass, wrapped round the bottle: bright where the light comes through, dark at the bottom
    where it settled, a few bubbles, the light of a window."""
    depth = Y / (TILE - 1)
    brightness = 1.2 - 0.75 * depth + 0.03 * noise(8)
    result = paint((0.50, 0.03, 0.03), brightness)
    bubbles = (rng.random((TILE, TILE)) < 0.02) & (Y < 20)
    result = np.where(bubbles[..., None], np.array((0.72, 0.17, 0.12)), result)
    # The top of the brew, a dark line where it meets the empty glass.
    result = np.where((Y < 2)[..., None], np.array((0.20, 0.03, 0.02)), glass_lights(result))
    return result, np.zeros((TILE, TILE)), np.full((TILE, TILE), 0.06), np.full((TILE, TILE), 0.35)


def glass():
    """Empty thick green glass."""
    result = paint((0.22, 0.32, 0.24), 1.1 - 0.3 * Y / (TILE - 1) + 0.03 * noise(8))
    return glass_lights(result), np.zeros((TILE, TILE)), np.full((TILE, TILE), 0.06), np.full((TILE, TILE), 0.45)


def cork():
    brightness = 1.0 + 0.12 * noise(16) + rng.normal(0.0, 0.08, (TILE, TILE))
    pits = rng.random((TILE, TILE)) < 0.07
    return (paint((0.46, 0.34, 0.20), np.where(pits, 0.45, brightness)), np.where(pits, -1.0, 0.2),
            np.full((TILE, TILE), 0.95), np.zeros((TILE, TILE)))


def cloth(color, blood=False):
    """Coarse weave, folds along the columns; with blood, old brown stains."""
    weave = np.where((X + Y) % 2 == 0, 0.05, -0.05)
    folds = 0.16 * np.sin(X * 2.0 * math.pi / 8.0 + 0.8 * np.sin(Y / 5.0))
    brightness = 1.0 + weave + folds + 0.06 * noise(8)
    result = paint(color, brightness * (0.7 + 0.3 * edge_dirt(4.0)))
    if blood:
        stain = np.clip(noise(8) * 0.6 + noise(16) * 0.3 - 0.2, 0.0, 1.0)
        result = blend(result, paint((0.26, 0.06, 0.035), brightness), 0.8 * stain)
    return result, folds * 4.0 + weave * 4.0, np.full((TILE, TILE), 0.95), np.zeros((TILE, TILE))


def crust_side():
    """The side of the loaf: burnt towards the bottom."""
    brightness = 1.05 - 0.5 * Y / (TILE - 1) + 0.12 * noise(16) + rng.normal(0.0, 0.05, (TILE, TILE))
    return (paint((0.36, 0.195, 0.09), brightness), 0.4 * noise(16), np.full((TILE, TILE), 0.9), np.zeros((TILE, TILE)))


def crumb():
    """The cut side of the bread: grey rye with holes."""
    brightness = 1.0 + 0.07 * noise(16) + rng.normal(0.0, 0.05, (TILE, TILE))
    holes = (rng.random((TILE, TILE)) < 0.10) | (np.kron(rng.random((16, 16)), np.ones((2, 2))) < 0.05)
    result = paint((0.50, 0.40, 0.26), np.where(holes, 0.6, brightness))
    return result, np.where(holes, -1.0, 0.2), np.full((TILE, TILE), 0.95), np.zeros((TILE, TILE))


def brushed(color, roughness, metal, strength=0.035):
    """Clean metal, polished: only the faint lines of the brush, lying across."""
    lines = np.repeat(rng.normal(0.0, 1.0, (TILE, 1)), TILE, axis=1) * strength
    return paint(color, 1.0 + lines), np.zeros((TILE, TILE)), np.full((TILE, TILE), roughness), np.full((TILE, TILE), metal)


def shell_paper():
    """The red case of a shell, wrapped round it: fine ribs along it, waxed, a dark band printed near the brass."""
    brightness = 1.0 + np.where(X % 4 == 0, -0.22, 0.0) + np.where(X % 4 == 1, 0.10, 0.0) + 0.03 * noise(8)
    result = paint((0.62, 0.075, 0.045), brightness)
    band = (Y >= 25) & (Y < 28)
    result = np.where(band[..., None], result * 0.35, result)
    return result, np.zeros((TILE, TILE)), np.full((TILE, TILE), 0.30), np.full((TILE, TILE), 0.10)


def shell_brass():
    return brushed((0.85, 0.63, 0.25), 0.22, 0.75)


def shell_crimp():
    """The mouth of a shell from above: the case folded shut in six folds."""
    dx, dy = X - 15.5, Y - 15.5
    radius = np.sqrt(dx ** 2 + dy ** 2)
    fold = np.abs(np.mod(np.arctan2(dy, dx) * 6.0 / (2.0 * math.pi), 1.0) - 0.5)
    brightness = 0.72 + 0.7 * fold + 0.02 * noise(8)
    brightness = np.where((fold < 0.07) & (radius > 2.0), 0.35, brightness)
    result = paint((0.58, 0.07, 0.042), np.where(radius < 2.0, 0.3, brightness))
    return result, np.zeros((TILE, TILE)), np.full((TILE, TILE), 0.4), np.zeros((TILE, TILE))


# The sheet of the letter is larger than a tile, or nothing could be read as writing on it.
SHEET_WIDTH, SHEET_HEIGHT = 64, 96


def sheet(is_written):
    """An old sheet: yellow, stained, brown at its edges, folded in four once; written over by hand on one side."""
    y, x = np.mgrid[0:SHEET_HEIGHT, 0:SHEET_WIDTH]

    def blotches(cell):
        grid = rng.normal(0.0, 1.0, (SHEET_HEIGHT // cell, SHEET_WIDTH // cell))
        return np.kron(grid, np.ones((cell, cell)))

    brightness = 1.0 + 0.035 * blotches(4) + 0.025 * blotches(2) + rng.normal(0.0, 0.02, (SHEET_HEIGHT, SHEET_WIDTH))
    result = paint((0.74, 0.60, 0.34), brightness)
    stain = np.clip(blotches(16) * 0.28 + blotches(8) * 0.18, 0.0, 1.0)
    result = blend(result, paint((0.50, 0.35, 0.16), brightness), 0.6 * stain)
    edge = np.minimum.reduce([x, y, SHEET_WIDTH - 1 - x, SHEET_HEIGHT - 1 - y]) + rng.normal(0.0, 0.9, x.shape)
    result = blend(result, paint((0.30, 0.18, 0.08), brightness), 0.8 * np.clip(1.0 - (edge + 0.5) / 5.0, 0.0, 1.0))
    for across, middle in ((x, SHEET_WIDTH // 2), (y, SHEET_HEIGHT // 2)):
        crease, light = across == middle, across == middle + 1
        result = np.where(crease[..., None], result * 0.76, np.where(light[..., None], np.minimum(result * 1.1, 1.0), result))
    if is_written:
        ink = np.zeros(x.shape)

        def write(baseline, first, last, tall):
            """Words along a line: letters of one or two texels, some reaching up or down, joined at the foot."""
            column = first
            while column < last - 2:
                word_end = min(column + int(rng.integers(4, 11)), last)
                for place in range(column, word_end):
                    ink[baseline, place] = 0.85 if rng.random() < 0.8 else 0.4
                    if (place - column) % 2 == 0:
                        reach = tall + (int(rng.integers(1, 3)) if rng.random() < 0.3 else 0)
                        ink[baseline - reach:baseline, place] = 0.9
                    elif rng.random() < 0.15:
                        ink[baseline + 1, place] = 0.8
                column = word_end + 2

        write(12, 9, 34, 2)
        for number, baseline in enumerate(range(21, 78, 5)):
            # The end of a paragraph is a shorter line, the next one begins further in.
            write(baseline, 12 if number in (0, 7) else 8, 34 if number == 6 else 57 - int(rng.integers(0, 4)), 1)
        write(86, 34, 54, 2)
        result = blend(result, np.broadcast_to(np.array((0.13, 0.075, 0.04)), result.shape), ink)
    return result, np.zeros(x.shape), np.full(x.shape, 0.92), np.zeros(x.shape)


# Where every tile lies in the atlas, from the top left, by its painter.
PAINTERS = {
    "Planks": lambda: planks((0.30, 0.225, 0.145), 4),
    "Cross": lambda: cross_planks((0.30, 0.225, 0.145), 4),
    "Iron": iron,
    "Brew": brew,
    "Glass": glass,
    "Cork": cork,
    "Rag": lambda: cloth((0.47, 0.42, 0.31), blood=True),
    "CrustSide": crust_side,
    "Crumb": crumb,
    "ShellPaper": shell_paper,
    "ShellBrass": shell_brass,
    "ShellCrimp": shell_crimp,
    "Board": lambda: planks((0.24, 0.185, 0.125), 2),
    "IronPlain": lambda: iron(rivets=False),
}
TILE_NAMES = list(PAINTERS)

# Where every picture lies in the atlas: its first row and column of tiles, how many rows and columns it takes.
REGIONS = {name: (*divmod(index, TILES_PER_ROW), 1, 1) for index, name in enumerate(TILE_NAMES)}
PAINTERS |= {"SheetFront": lambda: sheet(True), "SheetBack": lambda: sheet(False)}
REGIONS |= {"SheetFront": (4, 0, 3, 2), "SheetBack": (4, 2, 3, 2)}


def make_atlas():
    """Color, normal and metal-roughness images of the atlas, as float RGBA arrays with the top row first."""
    color = np.ones((*ATLAS_SIZE, 4), np.float32)
    normal = np.ones_like(color)
    metal_roughness = np.ones_like(color)
    for name, (row, column, rows, columns) in REGIONS.items():
        area = (slice(row * TILE, (row + rows) * TILE), slice(column * TILE, (column + columns) * TILE))
        tile_color, height, roughness, metal = PAINTERS[name]()
        color[area][..., :3] = np.clip(tile_color, 0.0, 1.0)
        # The slopes of the height tilt the normal (x to the right, y up the image).
        slope_x = (np.roll(height, -1, axis=1) - np.roll(height, 1, axis=1)) * 0.22
        slope_y = -(np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)) * 0.22
        n = np.stack([-slope_x, -slope_y, np.ones_like(height)], axis=-1)
        normal[area][..., :3] = n / np.linalg.norm(n, axis=-1, keepdims=True) * 0.5 + 0.5
        # glTF: green roughness, blue metalness.
        metal_roughness[area][..., 1] = np.clip(roughness, 0.0, 1.0)
        metal_roughness[area][..., 2] = np.clip(metal, 0.0, 1.0)
    return color, normal, metal_roughness


def make_image(name, pixels, is_data):
    # The color space first: changing it later makes Blender generate the image again, black.
    image = bpy.data.images.new(name, ATLAS_SIZE[1], ATLAS_SIZE[0], alpha=False, is_data=is_data)
    # Blender stores pixels from the bottom row up.
    image.pixels.foreach_set(np.ascontiguousarray(np.flipud(pixels), dtype=np.float32).ravel())
    image.update()
    image.pack()
    return image


def make_material():
    color, normal, metal_roughness = make_atlas()
    material = bpy.data.materials.new("Pickups")
    material.use_nodes = True
    nodes = material.node_tree.nodes
    links = material.node_tree.links
    shader = nodes["Principled BSDF"]

    def texture(image):
        node = nodes.new("ShaderNodeTexImage")
        node.image = image
        node.interpolation = "Closest"
        return node

    links.new(texture(make_image("Pickups", color, False)).outputs["Color"], shader.inputs["Base Color"])
    # One image for both, as glTF stores them: the exporter keeps it as it is.
    separate = nodes.new("ShaderNodeSeparateColor")
    links.new(texture(make_image("Pickups_MetalRough", metal_roughness, True)).outputs["Color"], separate.inputs["Color"])
    links.new(separate.outputs["Green"], shader.inputs["Roughness"])
    links.new(separate.outputs["Blue"], shader.inputs["Metallic"])
    normal_map = nodes.new("ShaderNodeNormalMap")
    links.new(texture(make_image("Pickups_Normal", normal, True)).outputs["Color"], normal_map.inputs["Color"])
    links.new(normal_map.outputs["Normal"], shader.inputs["Normal"])
    return material


# --- Geometry ------------------------------------------------------------------------------------------------------------

def tile_point(name, u, v):
    """The point (u, v) of a tile (0..1, v up) in the atlas, half a texel inside its edges."""
    row, column, rows, columns = REGIONS[name]
    inset_u, inset_v = 0.5 / TILE / columns, 0.5 / TILE / rows
    u = inset_u + min(max(u, 0.0), 1.0) * (1.0 - 2.0 * inset_u)
    v = inset_v + min(max(v, 0.0), 1.0) * (1.0 - 2.0 * inset_v)
    return (column + u * columns) / TILES_PER_ROW, 1.0 - (row + (1.0 - v) * rows) / TILE_ROWS


class Builder:
    """Collects the faces of a model, each with its tile."""

    def __init__(self, name, material):
        self.name = name
        self.material = material
        self.bm = bmesh.new()
        self.uv = self.bm.loops.layers.uv.new("UVMap")

    def face(self, points, tile, uvs, smooth=False):
        face = self.bm.faces.new([self.bm.verts.new(point) for point in points])
        face.smooth = smooth
        for loop, (u, v) in zip(face.loops, uvs):
            loop[self.uv].uv = tile_point(tile, u, v)

    def box(self, center, size, tile, tiles=None, matrix=None, part=1.0):
        """A box; tiles names other tiles for some of its sides (front, back, left, right, top, bottom). Its front is -Y.
        part: the share of the tile a small box takes, so its texels are not squeezed."""
        x, y, z = (extent / 2.0 for extent in size)
        sides = {
            "front": ((-x, -y, -z), (x, -y, -z), (x, -y, z), (-x, -y, z)),
            "back": ((x, y, -z), (-x, y, -z), (-x, y, z), (x, y, z)),
            "left": ((-x, y, -z), (-x, -y, -z), (-x, -y, z), (-x, y, z)),
            "right": ((x, -y, -z), (x, y, -z), (x, y, z), (x, -y, z)),
            "top": ((-x, -y, z), (x, -y, z), (x, y, z), (-x, y, z)),
            "bottom": ((-x, y, -z), (x, y, -z), (x, -y, -z), (-x, -y, -z)),
        }
        matrix = Matrix.Translation(center) @ (matrix if matrix is not None else Matrix.Identity(4))
        for side, corners in sides.items():
            name = (tiles or {}).get(side, tile)
            self.face([matrix @ Vector(corner) for corner in corners], name,
                      ((0, 0), (part, 0), (part, part), (0, part)))

    def lathe(self, rings, segments, tiles, center=(0, 0, 0), wraps=2, depth=1.0, matrix=None,
              smooth=True):
        """Rings (radius, height) from the bottom up, joined by walls, each with its tile of tiles; closed where the
        radius is 0. The tile goes wraps times round. depth: how deep it is for its width (an ellipse)."""
        matrix = Matrix.Translation(center) @ (matrix if matrix is not None else Matrix.Identity(4))

        def point(radius, height, index):
            angle = 2.0 * math.pi * index / segments
            return matrix @ Vector((math.sin(angle) * radius, -math.cos(angle) * radius * depth, height))

        # A run of rings with the same tile shares its height, so the picture goes on over them.
        for level in range(len(rings) - 1):
            name = tiles[level]
            first = level
            while first > 0 and tiles[first - 1] == name:
                first -= 1
            last = level
            while last + 1 < len(tiles) and tiles[last + 1] == name:
                last += 1
            span = [0.0]
            for index in range(first, last + 1):
                span.append(span[-1] + math.dist(rings[index], rings[index + 1]))
            v0, v1 = span[level - first] / span[-1], span[level - first + 1] / span[-1]
            (r0, h0), (r1, h1) = rings[level], rings[level + 1]
            for index in range(segments):
                step = wraps / segments
                u0 = (index * step) % 1.0
                u1 = u0 + step
                points = [point(r0, h0, index), point(r0, h0, index + 1), point(r1, h1, index + 1), point(r1, h1, index)]
                uvs = [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]
                if r0 < 1e-5:
                    points, uvs = points[1:], uvs[1:]
                elif r1 < 1e-5:
                    points, uvs = points[:3], uvs[:3]
                self.face(points, name, uvs, smooth=smooth)

    def finish(self):
        """The model as an object, the middle of its box at the origin."""
        bmesh.ops.remove_doubles(self.bm, verts=self.bm.verts, dist=1e-5)
        mesh = bpy.data.meshes.new(self.name)
        self.bm.to_mesh(mesh)
        self.bm.free()
        mesh.materials.append(self.material)
        obj = bpy.data.objects.new(self.name, mesh)
        bpy.context.collection.objects.link(obj)
        low = Vector([min(vertex.co[axis] for vertex in mesh.vertices) for axis in range(3)])
        high = Vector([max(vertex.co[axis] for vertex in mesh.vertices) for axis in range(3)])
        mesh.transform(Matrix.Translation(-(low + high) / 2.0))
        size = high - low
        triangles = sum(len(polygon.vertices) - 2 for polygon in mesh.polygons)
        print(f"PICKUP {self.name}: {size.x:.2f} x {size.y:.2f} x {size.z:.2f} m, {triangles} triangles")
        return obj


# --- The things (meters, Blender: Z up, the front -Y) --------------------------------------------------------------------

def make_health_large(material):
    """The box of a healer, a cube: boards bound with iron, the cross on its lid and on all four sides, so it is seen
    however the box has turned."""
    model = Builder("HealthLarge", material)
    side, height, lid = 0.50, 0.42, 0.095
    model.box((0, 0, height / 2), (side, side, height), "Cross", {"top": "Planks", "bottom": "Planks"})
    # The lid, a little wider than the box.
    model.box((0, 0, height + 0.012 + lid / 2), (side + 0.03, side + 0.03, lid), "Board", {"top": "Cross"})
    model.box((0, 0, height + 0.006), (side - 0.02, side - 0.02, 0.012), "IronPlain")
    # Iron on the corners of the box, and at the ends of the lid.
    for sx in (-1, 1):
        for sy in (-1, 1):
            model.box((sx * (side / 2 - 0.018), sy * (side / 2 - 0.018), height / 2), (0.055, 0.055, height + 0.004),
                      "IronPlain", part=0.6)
        model.box((sx * 0.228, 0, height + 0.012 + lid / 2), (0.05, side + 0.045, lid + 0.015), "Iron", part=1.0)
    # The hasp in the middle of the front.
    model.box((0, -side / 2 - 0.022, height + 0.025), (0.07, 0.018, 0.10), "Iron")
    return model.finish()


def make_health_medium(material):
    """A round bottle of thick glass, two thirds full of red brew, stopped with a cork, a stained rag tied round its neck."""
    model = Builder("HealthMedium", material)
    rings = [(0.0, 0.012), (0.060, 0.0), (0.090, 0.012), (0.110, 0.042), (0.118, 0.080), (0.114, 0.125), (0.096, 0.166),
             (0.066, 0.197), (0.042, 0.222), (0.035, 0.245), (0.034, 0.285), (0.048, 0.290), (0.048, 0.312), (0.030, 0.314)]
    tiles = ["Brew"] * 6 + ["Glass"] * 7
    model.lathe(rings, 18, tiles)
    # The cork, sunk into the neck and a little crooked.
    model.lathe([(0.030, 0.300), (0.034, 0.345), (0.029, 0.352), (0.0, 0.354)], 8, ["Cork"] * 3, center=(0.002, 0.0, 0.0))
    # The rag: two turns round the neck, and two ends hanging down over the shoulder.
    model.lathe([(0.036, 0.226), (0.056, 0.232), (0.054, 0.248), (0.036, 0.254)], 8, ["Rag"] * 3, wraps=2)
    model.lathe([(0.036, 0.246), (0.052, 0.252), (0.049, 0.264), (0.034, 0.270)], 8, ["Rag"] * 3, wraps=2)
    for turn, length, lean in ((0.35, 0.125, 40), (-0.25, 0.095, 47)):
        matrix = (Matrix.Rotation(turn, 4, "Z") @ Matrix.Translation((0, -0.052, 0.244)) @
                  Matrix.Rotation(math.radians(-lean), 4, "X") @ Matrix.Translation((0, 0, -length / 2)))
        model.box((0, 0, 0), (0.042, 0.007, length), "Rag", matrix=matrix, part=0.9)
    # The knot.
    model.box((0.005, -0.056, 0.246), (0.032, 0.024, 0.028), "Rag", matrix=Matrix.Rotation(0.5, 4, "Y"), part=0.4)
    return model.finish()


def make_bread(material):
    """A thick slice of rye, bitten: three bites out of its upper corner."""
    model = Builder("HealthSmall", material)
    # Its outline seen from the front (x, z), against the clock from the lower left: straight sides, a domed top.
    shape = [(-0.075, 0.0), (0.0, -0.003), (0.075, 0.0), (0.082, 0.045), (0.080, 0.075)]
    crusts = len(shape) - 1
    # The bites: arcs that cut into the bread, each from where the one before ended.
    ends = [(0.080, 0.075), (0.050, 0.082), (0.028, 0.104), (0.012, 0.139)]
    for start, end in zip(ends, ends[1:]):
        for step in range(1, 5):
            share = step / 4.0
            sink = 0.013 * math.sin(math.pi * share)
            along = Vector((end[0] - start[0], end[1] - start[1])).normalized()
            shape.append((start[0] + (end[0] - start[0]) * share - along.y * sink,
                          start[1] + (end[1] - start[1]) * share + along.x * sink - sink * 0.5))
    bitten = len(shape) - 1
    shape += [(-0.022, 0.141), (-0.055, 0.131), (-0.080, 0.105), (-0.085, 0.075), (-0.082, 0.040)]
    half = 0.027

    def uv(point):
        return point[0] / 0.18 + 0.5, point[1] / 0.18 + 0.1

    model.face([Vector((x, -half, z)) for x, z in shape], "Crumb", [uv(point) for point in shape])
    model.face([Vector((x, half, z)) for x, z in reversed(shape)], "Crumb", [uv(point) for point in reversed(shape)])
    for index, (x, z) in enumerate(shape):
        after_x, after_z = shape[(index + 1) % len(shape)]
        is_bitten = crusts <= index < bitten
        u = (index * 0.27) % 0.7
        model.face([Vector((after_x, -half, after_z)), Vector((x, -half, z)), Vector((x, half, z)),
                    Vector((after_x, half, after_z))], "Crumb" if is_bitten else "CrustSide",
                   ((u, 0.2), (u + 0.25, 0.2), (u + 0.25, 0.6), (u, 0.6)))
    return model.finish()


def make_shells(material):
    """Two shells of a shotgun, as large as a hand, side by side and leaning the same way: what they are
    for is seen from across a hall."""
    model = Builder("Shells", material)
    for side in (-1, 1):
        matrix = Matrix.Rotation(math.radians(14), 4, "Y") @ Matrix.Translation((side * 0.073, 0.0, 0.0))
        # The brass: a rim at the foot, the cup, a small step where the case goes into it.
        model.lathe([(0.0, 0.0), (0.067, 0.0), (0.070, 0.004), (0.070, 0.014), (0.062, 0.019), (0.062, 0.108),
                     (0.0595, 0.112)], 16, ["ShellBrass"] * 6, matrix=matrix, wraps=2)
        model.lathe([(0.0595, 0.110), (0.0595, 0.335), (0.054, 0.348)], 16, ["ShellPaper"] * 2, matrix=matrix, wraps=3)
        # The mouth, folded shut and a little sunk.
        for index in range(16):
            points = [(2.0 * math.pi * step / 16, radius, height) for step, radius, height in
                      ((index, 0.054, 0.348), (index + 1, 0.054, 0.348), (index, 0.0, 0.338))]
            model.face([matrix @ Vector((math.sin(a) * r, -math.cos(a) * r, z)) for a, r, z in points], "ShellCrimp",
                       [(0.5 + 0.49 * math.sin(a) * r / 0.054, 0.5 - 0.49 * math.cos(a) * r / 0.054) for a, r, _ in points])
    return model.finish()


def make_letter(material):
    """An old sheet as large as a page, written by hand, unfolded: its top and foot still curl, its edges are ragged."""
    model = Builder("Letter", material)
    width, height, half = 0.215, 0.300, 0.0012
    columns, rows = 8, 12
    ragged = {(column, row): (rng.uniform(-0.003, 0.003) if column in (0, columns) else 0.0,
                              rng.uniform(-0.003, 0.003) if row in (0, rows) else 0.0)
              for column in range(columns + 1) for row in range(rows + 1)}

    def point(column, row, side):
        u, v = column / columns, row / rows
        shift_x, shift_z = ragged[column, row]
        # The top curls to the reader, the foot away; the creases of the folds stand out a little; one corner is bent.
        curl = -0.060 * max(v - 0.72, 0.0) ** 1.6 * 8.0 + 0.050 * max(0.25 - v, 0.0) ** 1.6 * 8.0
        fold = 0.010 * abs(2.0 * u - 1.0) + 0.006 * abs(2.0 * v - 1.0)
        corner = -0.035 * max(u - v - 0.55, 0.0) * 2.0
        return Vector(((u - 0.5) * width + shift_x, curl + fold + corner + side * half, v * height + shift_z))

    for column in range(columns):
        for row in range(rows):
            keys = [(column, row), (column + 1, row), (column + 1, row + 1), (column, row + 1)]
            uvs = [(c / columns, r / rows) for c, r in keys]
            model.face([point(c, r, -1) for c, r in keys], "SheetFront", uvs, smooth=True)
            model.face([point(c, r, 1) for c, r in reversed(keys)], "SheetBack",
                       [(1.0 - u, v) for u, v in reversed(uvs)], smooth=True)
    border = ([(column, 0) for column in range(columns)] + [(columns, row) for row in range(rows)] +
              [(column, rows) for column in range(columns, 0, -1)] + [(0, row) for row in range(rows, 0, -1)])
    for start, end in zip(border, border[1:] + border[:1]):
        model.face([point(*end, -1), point(*start, -1), point(*start, 1), point(*end, 1)], "SheetBack",
                   ((0, 0), (0.1, 0), (0.1, 0.02), (0, 0.02)))
    return model.finish()


# --- Export ---------------------------------------------------------------------------------------------------------------

def export(obj):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUTPUT, obj.name + ".glb"), use_selection=True, export_format="GLB",
                              export_yup=True, export_apply=True, export_animations=False)


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    os.makedirs(OUTPUT, exist_ok=True)
    material = make_material()
    models = [build(material) for build in (make_health_large, make_health_medium, make_bread, make_shells,
                                                 make_letter)]
    for model in models:
        export(model)


# MakeFlashlight.py takes the builder and the painters from here.
if __name__ == "__main__":
    main()
