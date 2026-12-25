# A picture of the flashlight, to be looked at before it goes into the game: turned four ways, and next to the letter and the
# shells, as large as in the game, on the flagstones of the level.
#
# Run from the repository root, after MakeFlashlight.py and MakePickups.py:
#   blender -b --python Tools/Blender/ShowFlashlight.py
# Reads Build/Pickups/*.glb, writes Build/FlashlightPreview.png.

import math
import os
import sys

import bpy
from mathutils import Vector

sys.path.insert(0, os.path.join(os.getcwd(), "Tools", "Blender"))
sys.dont_write_bytecode = True
import ShowPickups as base  # noqa: E402

# The name, the longest side in the game (PickupKind::size), the place on the floor, how far it has turned (degrees).
THINGS = (
    ("Flashlight", 1.0, (-1.35, 0.55), -20),
    ("Flashlight", 1.0, (0.0, 0.55), 62),
    ("Flashlight", 1.0, (1.35, 0.55), 200),
    ("Letter", 0.42, (-0.55, -0.85), -15),
    ("Flashlight", 0.48, (0.05, -0.85), -20),
    ("Shells", 0.42, (0.62, -0.85), -22),
    ("Flashlight", 0.48, (1.25, -0.85), 110),
)


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    base.add_floor()
    for name, size, (x, y), turn in THINGS:
        obj = base.load(name)
        scale = size / max(obj.dimensions)
        obj.scale = (scale,) * 3
        obj.location = (x, y, obj.dimensions.z / 2.0 * scale + 0.05)
        obj.rotation_euler = (obj.rotation_euler.x, 0.0, math.radians(turn))
    base.render_scene("FlashlightPreview.png", (0.0, -4.3, 2.4), (0.0, 0.0, 0.25), 50, 1000)


main()
