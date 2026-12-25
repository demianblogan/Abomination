# A picture of all the things to pick up, to be looked at before any of them goes into the game: the armors from the front
# and from behind, the rest in a row before them, as large next to each other as in the game, on the flagstones of the
# level.
#
# Run from the repository root, after MakePickups.py and MakeArmor.py:
#   blender -b --python Tools/Blender/ShowPickups.py
# Reads Build/Pickups/*.glb, writes Build/PickupsPreview.png and, the armors from near, Build/ArmorPreview.png.

import math
import os

import bpy
from mathutils import Vector

ROOT = os.getcwd()
MODELS = os.path.join(ROOT, "Build", "Pickups")

# The rows, from the farthest: how far away, the gap between two, whether each is also shown from behind, and the longest
# sides (PickupKind::size).
ROWS = (
    (1.05, 0.10, True, {"ArmorSmall": 0.56, "ArmorMedium": 0.62, "ArmorLarge": 0.72}),
    (-0.75, 0.14, False, {"HealthLarge": 0.68, "HealthMedium": 0.43, "HealthSmall": 0.24, "Shells": 0.42, "Letter": 0.42}),
)


def load(name):
    bpy.ops.import_scene.gltf(filepath=os.path.join(MODELS, name + ".glb"))
    obj = [each for each in bpy.context.selected_objects if each.type == "MESH"][0]
    obj.rotation_mode = "XYZ"
    return obj


def add_floor():
    material = bpy.data.materials.new("Floor")
    material.use_nodes = True
    nodes, links = material.node_tree.nodes, material.node_tree.links
    image = nodes.new("ShaderNodeTexImage")
    image.image = bpy.data.images.load(os.path.join(ROOT, "Assets", "Textures", "Episode1", "Floor_MossyFlagstone.png"))
    image.interpolation = "Closest"
    links.new(image.outputs["Color"], nodes["Principled BSDF"].inputs["Base Color"])
    bpy.ops.mesh.primitive_plane_add(size=12.0)
    floor = bpy.context.object
    floor.data.materials.append(material)
    for loop in floor.data.uv_layers.active.data:
        loop.uv = loop.uv * 4.5


def render_scene(name, place, target, lens, height):
    """The light of a dull day and the camera, looking from place at target; writes Build/name."""
    scene = bpy.context.scene
    bpy.ops.object.camera_add(location=place)
    camera = bpy.context.object
    camera.rotation_euler = (Vector(target) - camera.location).to_track_quat("-Z", "Y").to_euler()
    camera.data.lens = lens
    scene.camera = camera
    for energy, color, angles in ((3.0, (1.0, 0.93, 0.80), (48, 10, -35)), (0.9, (0.65, 0.80, 0.75), (60, 0, 120))):
        bpy.ops.object.light_add(type="SUN")
        light = bpy.context.object
        light.data.energy, light.data.color = energy, color
        light.rotation_euler = [math.radians(angle) for angle in angles]
    world = bpy.data.worlds.new("World")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.17, 0.19, 0.16, 1.0)
    scene.world = world
    scene.render.engine = "BLENDER_EEVEE"
    scene.view_settings.view_transform = "Standard"
    scene.render.resolution_x, scene.render.resolution_y = 1920, height
    scene.render.filepath = os.path.join(ROOT, "Build", name)
    bpy.ops.render.render(write_still=True)
    return camera


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    add_floor()
    for y, gap, is_turned, sizes in ROWS:
        turns = (-22, 152) if is_turned else (-22,)
        x = -(sum(sizes.values()) * len(turns) + gap * (len(sizes) * len(turns) - 1)) / 2.0
        for name, size in sizes.items():
            obj = load(name)
            base = obj.rotation_euler.x
            scale = size / max(obj.dimensions)
            half = obj.dimensions.z / 2.0 * scale
            for index, turn in enumerate(turns):
                shown = obj if index == 0 else obj.copy()
                if index > 0:
                    bpy.context.collection.objects.link(shown)
                shown.scale = (scale,) * 3
                shown.location = (x + size / 2.0, y, half + 0.03)
                shown.rotation_euler = (base, 0.0, math.radians(turn))
                x += size + gap

    camera = render_scene("PickupsPreview.png", (0.0, -5.2, 3.6), (0.0, 0.05, 0.15), 50, 1000)
    scene = bpy.context.scene
    camera.location = (0.0, -3.6, 1.75)
    camera.rotation_euler = (Vector((0.0, 1.05, 0.33)) - camera.location).to_track_quat("-Z", "Y").to_euler()
    camera.data.lens = 41
    for obj in scene.objects:
        obj.hide_render = obj.type == "MESH" and obj.location.y < -0.5
    scene.render.resolution_y = 560
    scene.render.filepath = os.path.join(ROOT, "Build", "ArmorPreview.png")
    bpy.ops.render.render(write_still=True)


# ShowFlashlight.py takes the floor, the loading and the light from here.
if __name__ == "__main__":
    main()
