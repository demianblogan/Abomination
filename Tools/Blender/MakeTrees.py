# Makes the dead trees and the dry bushes of the courtyard of Episode 1: bare, crooked wood without leaves (no
# transparent textures needed), textured with the bark of the level (Bark_DeadTree, its normal and roughness maps from
# Tools/MaterialMaps).
#   - DeadTree: a tall gnarled tree (about 7 m), its crown a tangle of bare branches;
#   - DeadTreeSlender: a straight, slender tree (about 6 m), its limbs climbing the trunk one after the other on
#     alternate sides and reaching out wide, one of the low ones broken off: so standing among the others it does not look
#     like the same tree;
#   - DeadTreeBroken: a trunk snapped at about 3 m, a jagged top, two short branches;
#   - DeadBush, DeadBushLow: dry twigs growing from one root, a tall narrow bush and a low wide one.
#
# Every piece of wood is a tube along a crooked line: rings of a few vertices (6 on a trunk, 3 on a twig) at the points
# of the line, getting thinner towards its end, which closes in a point. Branches grow out of the side of their parent
# (they start inside it, so no seam shows). The bark is wrapped round each tube: u goes round it (repeating about every
# metre of its girth, at least once), v along it, one repeat per metre, as the walls show their textures (64 pixels per
# 2 m). Everything is random but fixed: each model has its own seed, so running the script again gives the same models.
#
# Models are in metres, Blender Z up; the game places a model by the middle of its box (see MakeLightSources.py), so
# every model is moved to have the middle of its box at its origin; the script prints half its height for placing it.
#
# Run from the repository root:
#   blender -b --python Tools/Blender/MakeTrees.py -- [--install]
# Writes the .glb files to Build/Trees, to be looked at first, or with --install to Assets/Models/Props; and a preview
# of all of them, Build/TreesPreview.png.

import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

ROOT = os.getcwd()
ARGUMENTS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUTPUT = (os.path.join(ROOT, "Assets", "Models", "Props") if "--install" in ARGUMENTS
          else os.path.join(ROOT, "Build", "Trees"))
PREVIEW = os.path.join(ROOT, "Build", "TreesPreview.png")
TEXTURES = os.path.join(ROOT, "Assets", "Textures", "Episode1")


# --- Material -----------------------------------------------------------------------------------------------------------

def make_material():
    """The bark: its color, normal map and metal-roughness map as they lie in Assets (the exporter embeds them)."""
    material = bpy.data.materials.new("Bark_DeadTree")
    material.use_nodes = True
    nodes, links = material.node_tree.nodes, material.node_tree.links
    shader = nodes["Principled BSDF"]

    def texture(file_name, is_data):
        node = nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(os.path.join(TEXTURES, file_name))
        # The color space first: changing it later makes Blender read the image again.
        node.image.colorspace_settings.name = "Non-Color" if is_data else "sRGB"
        # Nearest texels, as the game shows its pixel textures.
        node.interpolation = "Closest"
        return node

    links.new(texture("Bark_DeadTree.png", False).outputs["Color"], shader.inputs["Base Color"])
    # glTF keeps roughness in green and metalness in blue of one image; the exporter takes them through a separator.
    separate = nodes.new("ShaderNodeSeparateColor")
    links.new(texture("Bark_DeadTree_MetalRough.png", True).outputs["Color"], separate.inputs["Color"])
    links.new(separate.outputs["Green"], shader.inputs["Roughness"])
    links.new(separate.outputs["Blue"], shader.inputs["Metallic"])
    normal_map = nodes.new("ShaderNodeNormalMap")
    links.new(texture("Bark_DeadTree_Normal.png", True).outputs["Color"], normal_map.inputs["Color"])
    links.new(normal_map.outputs["Normal"], shader.inputs["Normal"])
    return material


# --- Geometry -----------------------------------------------------------------------------------------------------------

class Wood:
    """The mesh of one model being built: tubes are added to one bmesh with UVs."""

    def __init__(self):
        self.bm = bmesh.new()
        self.uv = self.bm.loops.layers.uv.new("UVMap")

    def tube(self, points, radii, segments):
        """A tube through points (Vectors) with a ring of segments vertices and radius radii[i] at each point, closed in
        a point after the last ring and with a flat cap at the first. The rings stay square to the line: each ring's
        frame is the previous one turned onto the new direction (so the tube does not twist)."""
        directions = []
        for i in range(len(points)):
            before = points[i] - points[i - 1] if i > 0 else points[1] - points[0]
            after = points[i + 1] - points[i] if i + 1 < len(points) else before
            directions.append((before.normalized() + after.normalized()).normalized())
        side = directions[0].orthogonal().normalized()

        # The girth repeats the bark about once a metre (at least once); along, once a metre.
        repeats = max(1, round(2 * math.pi * radii[0] / 1.0))
        rings, along, previous = [], 0.0, directions[0]
        for i, (point, direction, radius) in enumerate(zip(points, directions, radii)):
            side = previous.rotation_difference(direction) @ side
            previous = direction
            other = direction.cross(side)
            if i > 0:
                along += (points[i] - points[i - 1]).length
            ring = []
            for k in range(segments):
                angle = 2 * math.pi * k / segments
                ring.append(self.bm.verts.new(point + radius * (math.cos(angle) * side + math.sin(angle) * other)))
            rings.append((ring, along))

        # The sides, quads between rings; u of the last corner is `repeats`, not 0, so the seam has no backward jump.
        for (ring0, v0), (ring1, v1) in zip(rings, rings[1:]):
            for k in range(segments):
                k1 = (k + 1) % segments
                face = self.bm.faces.new((ring0[k], ring0[k1], ring1[k1], ring1[k]))
                u0, u1 = repeats * k / segments, repeats * (k + 1) / segments
                for loop, uv in zip(face.loops, ((u0, v0), (u1, v0), (u1, v1), (u0, v1))):
                    loop[self.uv].uv = uv

        # The point at the end, a little beyond the last ring, and the flat cap at the start (inside the parent).
        last, v_last = rings[-1]
        tip = self.bm.verts.new(points[-1] + directions[-1] * radii[-1] * 2)
        for k in range(segments):
            k1 = (k + 1) % segments
            face = self.bm.faces.new((last[k], last[k1], tip))
            for loop, uv in zip(face.loops, ((repeats * k / segments, v_last), (repeats * (k + 1) / segments, v_last),
                                             (repeats * (k + 0.5) / segments, v_last + 0.1))):
                loop[self.uv].uv = uv
        first, _ = rings[0]
        face = self.bm.faces.new(list(reversed(first)))
        for loop in face.loops:
            loop[self.uv].uv = (0.5 + 0.5 * math.cos(loop.vert.index), 0.5 + 0.5 * math.sin(loop.vert.index))

    def finish(self, name, material):
        self.bm.normal_update()
        mesh = bpy.data.meshes.new(name)
        self.bm.to_mesh(mesh)
        self.bm.free()
        mesh.materials.append(material)
        # Flat faces: the low-poly look of the other props.
        for polygon in mesh.polygons:
            polygon.use_smooth = False
        obj = bpy.data.objects.new(name, mesh)
        bpy.context.collection.objects.link(obj)

        # The middle of its box at the origin (the game places a model by it).
        corners = [vertex.co for vertex in mesh.vertices]
        low = Vector([min(corner[axis] for corner in corners) for axis in range(3)])
        high = Vector([max(corner[axis] for corner in corners) for axis in range(3)])
        mesh.transform(Matrix.Translation(-(low + high) / 2.0))
        half = (high - low) / 2.0 * 32.0
        triangles = sum(len(polygon.vertices) - 2 for polygon in mesh.polygons)
        print(f"TREE {name}: {triangles} triangles, half box {half.x:.1f} x {half.y:.1f} x {half.z:.1f} units"
              f" (its origin {half.z:.1f} above the ground)")
        return obj


def crooked_line(rng, start, direction, length, pieces, bend):
    """Points from start along direction for length, in pieces, each turned at random by up to bend radians (and kept
    from drooping below the horizontal by more than a little)."""
    points, point, direction = [start.copy()], start.copy(), direction.normalized()
    for _ in range(pieces):
        axis = direction.orthogonal().normalized()
        axis.rotate(Matrix.Rotation(rng.uniform(0, 2 * math.pi), 3, direction))
        direction = (Matrix.Rotation(rng.uniform(0.3, 1.0) * bend, 3, axis) @ direction).normalized()
        if direction.z < -0.2:
            direction.z = -0.2
            direction.normalize()
        point = point + direction * (length / pieces)
        points.append(point)
    return points


def grow(wood, rng, start, direction, length, radius, depth, spread, broken=False):
    """A branch and, while depth lasts, the branches growing out of it: two or three from its upper half, turned
    spread radians away from it (around it at random), 0.55..0.75 its length and a little thinner than it is where they
    start. broken: a branch whose end has snapped off (it ends blunt, without children at its end)."""
    pieces = max(2, round(length / 0.6))
    points = crooked_line(rng, start, direction, length, pieces, 0.35)
    end_radius = radius * (0.55 if broken else 0.25)
    radii = [radius + (end_radius - radius) * i / pieces for i in range(pieces + 1)]
    segments = 6 if radius > 0.12 else 5 if radius > 0.05 else 4 if radius > 0.02 else 3
    wood.tube(points, radii, segments)
    if depth == 0:
        return
    for _ in range(rng.choice((2, 2, 3))):
        i = rng.randint(pieces // 2, pieces - (1 if broken else 0))
        i = min(i, pieces - 1)
        along = (points[i + 1] - points[i]).normalized()
        axis = along.orthogonal().normalized()
        axis.rotate(Matrix.Rotation(rng.uniform(0, 2 * math.pi), 3, along))
        child = (Matrix.Rotation(spread * rng.uniform(0.7, 1.2), 3, axis) @ along).normalized()
        child.z = max(child.z, 0.15)
        grow(wood, rng, points[i], child, length * rng.uniform(0.55, 0.75), radii[i] * 0.6, depth - 1,
             spread, broken=False)


def roots(wood, rng, radius, count):
    """Roots spreading from the foot of the trunk, half sunk into the ground: short thick tubes bending down."""
    for k in range(count):
        angle = 2 * math.pi * (k + rng.uniform(-0.2, 0.2)) / count
        out = Vector((math.cos(angle), math.sin(angle), 0.0))
        start = Vector((0.0, 0.0, radius * 1.2))
        points = [start, start + out * radius * 1.6 + Vector((0, 0, -radius * 0.7)),
                  start + out * radius * 3.2 + Vector((0, 0, -radius * 1.5))]
        wood.tube(points, [radius * 0.55, radius * 0.35, radius * 0.15], 4)


def make_tree(material, seed=7, name="DeadTree"):
    rng, wood = random.Random(seed), Wood()
    roots(wood, rng, 0.32, 5)
    trunk = crooked_line(rng, Vector((0, 0, -0.1)), Vector((0, 0, 1)), 3.6, 6, 0.18)
    radii = [0.32 - 0.14 * i / 6 for i in range(7)]
    wood.tube(trunk, radii, 7)
    # The crown: limbs from the top half of the trunk and its top, each a tree of branches of its own.
    for k in range(5):
        i = 3 + k % 4
        axis = Vector((math.cos(k * 2.4), math.sin(k * 2.4), 0.0))
        direction = (Matrix.Rotation(rng.uniform(0.45, 0.85), 3, axis) @ Vector((0, 0, 1))).normalized()
        grow(wood, rng, trunk[min(i, 6)], direction, rng.uniform(2.0, 2.8), radii[min(i, 6)] * 0.7, 3, 0.6)
    return wood.finish(name, material)


def make_slender_tree(material, seed=21, name="DeadTreeSlender"):
    rng, wood = random.Random(seed), Wood()
    roots(wood, rng, 0.24, 4)
    trunk = crooked_line(rng, Vector((0, 0, -0.1)), Vector((0, 0, 1)), 4.6, 7, 0.1)
    radii = [0.24 - 0.15 * i / 7 for i in range(8)]
    wood.tube(trunk, radii, 6)
    # Limbs from 1.3 m up, every point of the trunk one, turning round it by about 140 degrees each time, steeper the
    # higher they are (and shorter); the lowest one is broken off.
    for i in range(2, 8):
        angle = i * 2.45
        axis = Vector((-math.sin(angle), math.cos(angle), 0.0))
        direction = (Matrix.Rotation(1.25 - 0.07 * i, 3, axis) @ Vector((0, 0, 1))).normalized()
        broken = i == 2
        length = 0.7 if broken else rng.uniform(1.9, 2.5) * (1.2 - 0.07 * i)
        grow(wood, rng, trunk[i] if i < 7 else trunk[7], direction, length, radii[min(i, 7)] * 0.6,
             0 if broken else 2, 0.6, broken=broken)
    return wood.finish(name, material)


def make_broken_tree(material):
    rng, wood = random.Random(33), Wood()
    roots(wood, rng, 0.36, 5)
    trunk = crooked_line(rng, Vector((0, 0, -0.1)), Vector((0, 0, 1)), 2.9, 4, 0.12)
    radii = [0.36, 0.33, 0.31, 0.3, 0.3]
    wood.tube(trunk[:-1], radii[:-1], 7)
    # The snapped top: splinters of different heights round the edge of the break, leaning out a little.
    top, below = trunk[-2], trunk[-2] - trunk[-3]
    for k in range(6):
        angle = 2 * math.pi * k / 6
        offset = Vector((math.cos(angle), math.sin(angle), 0.0)) * 0.18
        height = rng.uniform(0.25, 0.75)
        wood.tube([top + offset - below.normalized() * 0.1, top + offset * 1.25 + Vector((0, 0, height))],
                  [0.12, 0.03], 3)
    for i, length in ((1, 1.3), (2, 0.9)):
        axis = Vector((math.cos(i * 2.6), math.sin(i * 2.6), 0.0))
        direction = (Matrix.Rotation(1.0, 3, axis) @ Vector((0, 0, 1))).normalized()
        grow(wood, rng, trunk[i], direction, length, radii[i] * 0.45, 1, 0.7)
    return wood.finish("DeadTreeBroken", material)


def make_bush(material, name, seed, count, height, width):
    """Twigs from one root: count of them, leaning out from upright by more the further out they stand, height long
    (more or less), each with one or two side twigs."""
    rng, wood = random.Random(seed), Wood()
    for k in range(count):
        angle = 2 * math.pi * k / count + rng.uniform(-0.3, 0.3)
        lean = rng.uniform(0.25, 1.0) * width
        direction = Vector((math.cos(angle) * lean, math.sin(angle) * lean, 1.0)).normalized()
        start = Vector((rng.uniform(-0.05, 0.05), rng.uniform(-0.05, 0.05), -0.05))
        grow(wood, rng, start, direction, height * rng.uniform(0.7, 1.1), 0.022, 1, 0.6)
    return wood.finish(name, material)


# --- Export and preview -------------------------------------------------------------------------------------------------

def export(obj):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    path = os.path.join(OUTPUT, obj.name + ".glb")
    bpy.ops.export_scene.gltf(filepath=path, use_selection=True, export_format="GLB", export_yup=True,
                              export_apply=True, export_animations=False)
    print(f"EXPORTED {path}")


def render_preview(models):
    """All models side by side standing on the ground, in a grey-green light like the fog of the level."""
    scene = bpy.context.scene
    for obj, x in zip(models, (-6.0, -2.0, 1.6, 4.4, 6.4)):
        half = max(vertex.co.z for vertex in obj.data.vertices)
        obj.location = (x, 0.0, half)
    bpy.ops.mesh.primitive_plane_add(size=40, location=(0, 0, 0))
    ground = bpy.context.object
    ground_material = bpy.data.materials.new("Ground")
    ground_material.use_nodes = True
    ground_material.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.09, 0.1, 0.08, 1)
    ground.data.materials.append(ground_material)

    bpy.ops.object.camera_add(location=(0.4, -17.0, 3.2))
    camera = bpy.context.object
    camera.rotation_euler = (math.radians(86), 0.0, 0.0)
    camera.data.lens = 32
    scene.camera = camera
    bpy.ops.object.light_add(type="SUN", location=(0, 0, 10))
    sun = bpy.context.object
    sun.data.energy = 3.0
    sun.rotation_euler = (math.radians(50), math.radians(10), math.radians(-30))
    world = bpy.data.worlds.new("World")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.16, 0.18, 0.16, 1.0)
    world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.8
    scene.world = world
    scene.render.engine = "BLENDER_EEVEE"
    scene.render.resolution_x = 1600
    scene.render.resolution_y = 800
    scene.render.filepath = PREVIEW
    bpy.ops.render.render(write_still=True)


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    os.makedirs(OUTPUT, exist_ok=True)
    material = make_material()
    models = [make_tree(material), make_slender_tree(material), make_broken_tree(material),
              make_bush(material, "DeadBush", 5, 11, 1.1, 0.5), make_bush(material, "DeadBushLow", 9, 14, 0.7, 1.1)]
    for model in models:
        export(model)
    render_preview(models)


# Run as a script (not when MakeTreeCards.py imports the trees from here).
if __name__ == "__main__":
    main()
