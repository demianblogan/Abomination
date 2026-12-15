# Makes the overgrown leafy bushes of Episode 1 (the dead ones are in MakeTrees.py): a few bare twigs from one root, in
# the bark of the trees, and on them clumps of leaves: square cards with the picture of a clump (Leaves_Bush, from
# Tools/TextureGenerator/GrassTextures.cs), cut out of transparency like the grass (glTF alphaMode "MASK"; the level
# shader throws the transparent texels away, Lit.frag).
#   - BushRound: a round bush about 1.5 m high and 1.9 m wide;
#   - BushTall: a tall one, about 1.9 m high and 1.5 m wide, like an overgrown elder.
#
# Each card is a square of about half a meter turned at random, placed at the end of a twig and over the volume of the
# bush (an ellipsoid). It has both sides as two faces (the game culls back faces of models), and the normals of all its
# corners point out from the middle of the bush, not across the card: lit as one leafy ball, the light side towards the
# sun, instead of every card flashing light and dark by how it happens to turn.
#
# Models are in metres, Blender Z up, the middle of their box at the origin (see MakeTrees.py); the script prints half
# the height for placing them.
#
# Run from the repository root:
#   blender -b --python Tools/Blender/MakeBushes.py -- [--install]
# Writes the .glb files to Build/Bushes, to be looked at first, or with --install to Assets/Models/Props; and a preview
# of both, Build/BushesPreview.png.

import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import MakeTrees  # noqa: E402  (the bark material and the twigs)

ROOT = os.getcwd()
ARGUMENTS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUTPUT = (os.path.join(ROOT, "Assets", "Models", "Props") if "--install" in ARGUMENTS
          else os.path.join(ROOT, "Build", "Bushes"))
PREVIEW = os.path.join(ROOT, "Build", "BushesPreview.png")
TEXTURES = os.path.join(ROOT, "Assets", "Textures", "Episode1")


def make_leaf_material():
    """The leaves: their picture, cut out where it is transparent (alpha clip exports as alphaMode MASK), matte."""
    material = bpy.data.materials.new("Leaves_Bush")
    material.use_nodes = True
    nodes, links = material.node_tree.nodes, material.node_tree.links
    shader = nodes["Principled BSDF"]
    node = nodes.new("ShaderNodeTexImage")
    node.image = bpy.data.images.load(os.path.join(TEXTURES, "Leaves_Bush.png"))
    node.image.colorspace_settings.name = "sRGB"
    node.interpolation = "Closest"
    links.new(node.outputs["Color"], shader.inputs["Base Color"])
    # The alpha through a "round" (greater than 0.5) node: the glTF exporter reads that as a mask with cutoff 0.5.
    cutoff = nodes.new("ShaderNodeMath")
    cutoff.operation = "ROUND"
    links.new(node.outputs["Alpha"], cutoff.inputs[0])
    links.new(cutoff.outputs[0], shader.inputs["Alpha"])
    shader.inputs["Roughness"].default_value = 0.85
    shader.inputs["Metallic"].default_value = 0.0
    if hasattr(material, "surface_render_method"):
        material.surface_render_method = "DITHERED"
    return material


class Leaves:
    """The cards of leaves of one bush, gathered into one bmesh with UVs; the outward normal of every corner kept apart
    (set on the mesh at the end)."""

    def __init__(self, middle):
        self.bm = bmesh.new()
        self.uv = self.bm.loops.layers.uv.new("UVMap")
        self.middle = middle
        self.normals = []  # one per face corner, in the order of the faces and their loops

    def card(self, rng, center, size):
        # Two directions across the card, turned at random in every way.
        rotation = (Matrix.Rotation(rng.uniform(0, 2 * math.pi), 3, "Z") @
                    Matrix.Rotation(rng.uniform(-1.2, 1.2), 3, "X") @
                    Matrix.Rotation(rng.uniform(0, 2 * math.pi), 3, "Y"))
        right = rotation @ Vector((size / 2, 0, 0))
        up = rotation @ Vector((0, 0, size / 2))
        corners = [center - right - up, center + right - up, center + right + up, center - right + up]
        uvs = [(0, 0), (1, 0), (1, 1), (0, 1)]
        for order in ((0, 1, 2, 3), (3, 2, 1, 0)):  # the front, then the back
            verts = [self.bm.verts.new(corners[i]) for i in order]
            face = self.bm.faces.new(verts)
            for loop, i in zip(face.loops, order):
                loop[self.uv].uv = uvs[i]
                # Out from the middle of the bush, raised a little (the tops of bushes catch the sky).
                outward = (corners[i] - self.middle)
                outward.z = outward.z * 1.5 + 0.3
                self.normals.append(outward.normalized())

    def finish(self, mesh_name, material):
        mesh = bpy.data.meshes.new(mesh_name)
        self.bm.to_mesh(mesh)
        self.bm.free()
        mesh.materials.append(material)
        for polygon in mesh.polygons:
            polygon.use_smooth = True
        mesh.normals_split_custom_set(self.normals)
        return mesh


def centre(objects, name):
    """Join the objects into one named name, with the middle of its box at the origin; print half its box."""
    bpy.ops.object.select_all(action="DESELECT")
    for obj in objects:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    obj.name = name
    corners = [vertex.co for vertex in obj.data.vertices]
    low = Vector([min(corner[axis] for corner in corners) for axis in range(3)])
    high = Vector([max(corner[axis] for corner in corners) for axis in range(3)])
    obj.data.transform(Matrix.Translation(-(low + high) / 2.0))
    half = (high - low) / 2.0 * 32.0
    triangles = sum(len(polygon.vertices) - 2 for polygon in obj.data.polygons)
    print(f"BUSH {name}: {triangles} triangles, half box {half.x:.1f} x {half.y:.1f} x {half.z:.1f} units"
          f" (its origin {half.z:.1f} above the ground)")
    return obj


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    os.makedirs(OUTPUT, exist_ok=True)
    bark = MakeTrees.make_material()
    leaf_material = make_leaf_material()
    kinds = [("BushRound", 31, 1.1, 1.4, 9, 85, 0.5, 0.6),
             ("BushTall", 43, 1.7, 1.0, 7, 120, 0.5, 0.35)]
    models = []
    for name, seed, height, width, twigs, cards, size, lean in kinds:
        # The twigs: from one root, leaning out by lean (more the further out), each with a side twig or two. Not
        # through Wood.finish, which would centre them alone: the whole bush is centred once, twigs and leaves.
        rng = random.Random(seed)
        wood = MakeTrees.Wood()
        tips = []
        for k in range(twigs):
            angle = 2 * math.pi * k / twigs + rng.uniform(-0.4, 0.4)
            out = rng.uniform(0.3, 1.0) * lean
            direction = Vector((math.cos(angle) * out, math.sin(angle) * out, 1.0)).normalized()
            start = Vector((rng.uniform(-0.06, 0.06), rng.uniform(-0.06, 0.06), -0.05))
            # Short enough to end inside the leaves (their side twigs reach a little further).
            length = height * rng.uniform(0.45, 0.65) / max(1.0, math.hypot(out, 1.0) * 0.8)
            MakeTrees.grow(wood, rng, start, direction, length, 0.025, 1, 0.4)
            tips.append(start + direction * length)
        twig_mesh = bpy.data.meshes.new(name + "Twigs")
        wood.bm.normal_update()
        wood.bm.to_mesh(twig_mesh)
        wood.bm.free()
        twig_mesh.materials.append(bark)
        for polygon in twig_mesh.polygons:
            polygon.use_smooth = False
        twig_object = bpy.data.objects.new(name, twig_mesh)
        bpy.context.collection.objects.link(twig_object)

        # The leaves: a card at every twig end, the rest through the ellipsoid of the bush (width across, height up),
        # pushed out towards its surface (inside a bush only shade shows).
        middle = Vector((0, 0, height * 0.55))
        leaves = Leaves(middle)
        for tip in tips:
            leaves.card(rng, tip, size * rng.uniform(0.8, 1.1))
        for _ in range(cards - len(tips)):
            while True:
                point = Vector((rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(-1, 1)))
                if 0.05 < point.length <= 1.0:
                    break
            point = point.normalized() * (point.length ** 0.4)
            center = Vector((point.x * width / 2, point.y * width / 2, middle.z + point.z * (height - middle.z) * 0.95))
            center.z = max(center.z, size * 0.3)
            leaves.card(rng, center, size * rng.uniform(0.75, 1.15))
        leaf_object = bpy.data.objects.new(name + "Leaves", leaves.finish(name + "Leaves", leaf_material))
        bpy.context.collection.objects.link(leaf_object)
        models.append(centre([twig_object, leaf_object], name))
    for model in models:
        export(model)
    render_preview(models)


def export(obj):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    path = os.path.join(OUTPUT, obj.name + ".glb")
    bpy.ops.export_scene.gltf(filepath=path, use_selection=True, export_format="GLB", export_yup=True,
                              export_apply=True, export_animations=False, export_normals=True)
    print(f"EXPORTED {path}")


def render_preview(models):
    """The two side by side on the ground, in a grey-green light like the fog of the level, a weak sun from the left."""
    scene = bpy.context.scene
    for obj, x in zip(models, (-1.2, 1.2)):
        half = max(vertex.co.z for vertex in obj.data.vertices)
        obj.location = (x, 0.0, half)
    bpy.ops.mesh.primitive_plane_add(size=40, location=(0, 0, 0))
    ground = bpy.context.object
    ground_material = bpy.data.materials.new("Ground")
    ground_material.use_nodes = True
    ground_material.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.09, 0.1, 0.08, 1)
    ground.data.materials.append(ground_material)
    bpy.ops.object.camera_add(location=(0.1, -7.5, 1.3))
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
    scene.render.resolution_y = 700
    scene.render.filepath = PREVIEW
    bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    main()
