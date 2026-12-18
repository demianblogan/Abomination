# Prepares the axe for the game: "Hatchet (low poly)" by AndreyUEDev (Sketchfab, CC Attribution), exported to
# Assets/Models/Weapons/Axe.glb. Run with Blender 5.2 (any folder):
#   blender -b --factory-startup --python Tools/Blender/PrepareAxe.py -- <hatchet_low_poly.glb> [--preview <folder>]
#
# What it does:
#   1. Joins the handle and the blade into one mesh, with the transforms of the Sketchfab nodes applied.
#   2. Turns it so the handle lies along +Y with the head at its front end and the edge of the blade up (+Z), and puts the
#      middle of its box on the origin. The exporter turns +Y into the -Z the game looks along, so like the shotgun the
#      axe points forward, and the hands hold it as they are posed on it (see WeaponHands).
#   3. Paints over the brand of the maker burnt into the handle (a real trademark) with the wood of the handle next to
#      it, along the grain.
#   4. Scales the textures from 1024 x 1024 down to 128 x 128: the blocky look of the level. Half the shotgun's 256, as the
#      axe is held farther from the eyes: its pixels look as big as the shotgun's.
# With --preview it also renders the axe beside the shotgun of the game (the same scale and light) and saves the color
# texture, so both can be compared before the axe is used.

import math
import os
import sys

import bpy
import numpy
from mathutils import Matrix, Vector

arguments = sys.argv[sys.argv.index("--") + 1:]
SOURCE = arguments[0]
PREVIEW = os.path.abspath(arguments[arguments.index("--preview") + 1]) if "--preview" in arguments else None
ROOT = os.path.join(os.path.dirname(__file__), "..", "..")
TARGET = os.path.join(ROOT, "Assets", "Models", "Weapons", "Axe.glb")
SHOTGUN = os.path.join(ROOT, "Assets", "Models", "Weapons", "Shotgun.glb")
TEXTURE_SIZE = 128

# The brand on the color texture (pixels of the 1024 x 1024 original, from its top left corner), and where the wood that
# covers it is taken from: further up the handle, along its grain (the handle runs diagonally across the texture).
BRAND_BOX = (585, 445, 690, 550)
WOOD_OFFSET = (-150, -150)
BRAND_FEATHER = 14

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=SOURCE)

# ---------- 1. one mesh ----------
meshes = [obj for obj in bpy.data.objects if obj.type == 'MESH']
blade_center = None
for obj in meshes:
    matrix = obj.matrix_world.copy()
    obj.data.transform(matrix)
    is_blade = obj.parent is not None and obj.parent.name.startswith("blade")
    obj.parent = None
    obj.matrix_world = Matrix.Identity(4)
    if is_blade:
        points = numpy.array([vertex.co[:] for vertex in obj.data.vertices])
        blade_center = Vector(points.mean(axis=0))
for obj in list(bpy.data.objects):
    if obj.type != 'MESH':
        bpy.data.objects.remove(obj, do_unlink=True)
bpy.ops.object.select_all(action='DESELECT')
for obj in meshes:
    obj.select_set(True)
bpy.context.view_layer.objects.active = meshes[0]
bpy.ops.object.join()
axe = bpy.context.view_layer.objects.active
axe.name = "Axe"
axe.data.name = "Axe"

# ---------- 2. turned and centered ----------
# The handle is the longest direction of the points (the first principal axis); the head lies towards the middle of
# the blade, and the edge sticks out from the handle towards it too.
points = numpy.array([vertex.co[:] for vertex in axe.data.vertices])
middle = points.mean(axis=0)
_, _, axes = numpy.linalg.svd(points - middle, full_matrices=False)
along = Vector(axes[0]).normalized()
towards_blade = blade_center - Vector(middle)
if along.dot(towards_blade) < 0.0:
    along = -along
edge = (towards_blade - along * along.dot(towards_blade)).normalized()
side = along.cross(edge).normalized()
# The rows: what becomes x (side), y (along the handle) and z (the edge, up).
turn = Matrix((side, along, edge)).to_4x4()
axe.data.transform(turn)
points = numpy.array([vertex.co[:] for vertex in axe.data.vertices])
center = (points.min(axis=0) + points.max(axis=0)) / 2.0
axe.data.transform(Matrix.Translation(-Vector(center)))
size = points.max(axis=0) - points.min(axis=0)
print("Axe size (m): %.3f wide, %.3f long, %.3f high" % tuple(size))


# ---------- 3. and 4. the textures ----------
def read_pixels(image):
    width, height = image.size
    pixels = numpy.empty(width * height * 4, dtype=numpy.float32)
    image.pixels.foreach_get(pixels)
    return pixels.reshape(height, width, 4)


material = axe.data.materials[0]
color_image = material.node_tree.nodes["Principled BSDF"].inputs["Base Color"].links[0].from_node.image
for image in list(bpy.data.images):
    width, height = image.size
    if width == 0:
        continue
    if image == color_image:
        # Blender keeps the rows from the bottom up: the box is turned over. The wood is laid over the brand with soft
        # edges (a feather of BRAND_FEATHER pixels), so no seam shows.
        pixels = read_pixels(image)
        left, top, right, bottom = BRAND_BOX
        rows = slice(height - bottom, height - top)
        columns = slice(left, right)
        wood = pixels[height - bottom + WOOD_OFFSET[1] * -1:height - top + WOOD_OFFSET[1] * -1,
                      left + WOOD_OFFSET[0]:right + WOOD_OFFSET[0]]
        box_height, box_width = bottom - top, right - left
        y = numpy.minimum(numpy.arange(box_height), numpy.arange(box_height)[::-1])[:, None]
        x = numpy.minimum(numpy.arange(box_width), numpy.arange(box_width)[::-1])[None, :]
        mask = numpy.clip(numpy.minimum(x, y) / BRAND_FEATHER, 0.0, 1.0)[:, :, None]
        pixels[rows, columns, :3] = pixels[rows, columns, :3] * (1.0 - mask) + wood[:, :, :3] * mask
        image.pixels.foreach_set(pixels.ravel())
    if width > TEXTURE_SIZE:
        image.scale(TEXTURE_SIZE, TEXTURE_SIZE)
    image.pack()
    print("Texture", image.name, "scaled to", image.size[:])

# ---------- previews ----------
if PREVIEW is not None:
    os.makedirs(PREVIEW, exist_ok=True)
    copy = color_image.copy()
    copy.filepath_raw = os.path.join(PREVIEW, "AxeTexture.png")
    copy.file_format = 'PNG'
    copy.save()

    # The shotgun of the game beside it, 25 cm below.
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=os.path.abspath(SHOTGUN))
    shotgun_objects = [obj for obj in bpy.data.objects if obj not in before]
    for obj in shotgun_objects:
        if obj.parent is None:
            obj.location.z -= 0.25

    scene = bpy.context.scene
    scene.render.engine = 'BLENDER_WORKBENCH'
    scene.display.shading.light = 'STUDIO'
    scene.display.shading.color_type = 'TEXTURE'
    world = bpy.data.worlds.new("Preview")
    world.color = (0.17, 0.165, 0.12)
    scene.world = world
    scene.display.shading.background_type = 'WORLD'
    scene.render.resolution_x = 900
    scene.render.resolution_y = 600
    camera_data = bpy.data.cameras.new("Camera")
    camera_data.type = 'ORTHO'
    camera = bpy.data.objects.new("Camera", camera_data)
    scene.collection.objects.link(camera)
    scene.camera = camera
    # From the side, from above and at an angle.
    for name, location, rotation, scale in (
            ("Side", (-1.0, 0.0, 0.0), (math.radians(90), 0.0, math.radians(-90)), 0.9),
            ("Above", (0.0, 0.0, 1.0), (0.0, 0.0, 0.0), 0.9),
            ("Angle", (-0.6, -0.5, 0.45), (math.radians(60), 0.0, math.radians(-50)), 0.9)):
        camera.location = location
        camera.rotation_euler = rotation
        camera_data.ortho_scale = scale
        scene.render.filepath = os.path.join(PREVIEW, "Axe" + name + ".png")
        bpy.ops.render.render(write_still=True)

    for obj in shotgun_objects:
        bpy.data.objects.remove(obj, do_unlink=True)

bpy.ops.object.select_all(action='DESELECT')
axe.select_set(True)
bpy.ops.export_scene.gltf(filepath=os.path.abspath(TARGET), export_format='GLB', export_animations=False,
                          export_yup=True, use_selection=True)
print("Exported", os.path.abspath(TARGET))
