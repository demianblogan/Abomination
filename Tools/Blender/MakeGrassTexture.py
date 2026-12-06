# Draws the texture of the grass tufts of the level (Floor_DeadGrass gets tufts of it, see World::BuildGrassMesh): dry
# blades of grass on a transparent background, a cutout texture like the arched doors (the level shader throws
# transparent texels away, Lit.frag). A tuft is a few crossed quads, each with this whole picture on it, the roots of
# the blades on its bottom edge.
#
# The blades are drawn texel by texel in the colors of Floor_DeadGrass (dry ochre and khaki, darker at the roots) with
# a few grey-green ones of the moss of the walls, so the tufts look grown out of the ground under them. Every texel is
# fully opaque or fully transparent. The same seed always draws the same picture.
#
# Run from the repository root (writes the texture and an enlarged preview on the dead grass to Build/GrassPreview.png):
#   blender -b --python Tools/Blender/MakeGrassTexture.py

import math
import os
import random

import bpy
import numpy as np

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
TARGET = os.path.join(ROOT, "Assets", "Textures", "Episode1", "Grass_DeadTufts.png")
GROUND = os.path.join(ROOT, "Assets", "Textures", "Episode1", "Floor_DeadGrass.png")
PREVIEW = os.path.join(ROOT, "Build", "GrassPreview.png")

SIZE = 64

# The colors of a blade, from its root to its tip (0..255, as in the PNG). Dry straw and khaki like the light spots of
# Floor_DeadGrass, and a grey-green like the moss.
BLADE_COLORS = [
    ((44, 36, 20), (104, 86, 48)),   # straw
    ((40, 34, 22), (88, 76, 44)),    # khaki
    ((50, 40, 24), (120, 98, 58)),   # bleached
    ((36, 38, 26), (78, 82, 54)),    # grey-green
]


def draw_blade(rgba, rng):
    """One blade from the bottom edge up: a curve that leans to one side more and more (a parabola), two texels wide
    at the root and one at the tip, darker at the root."""
    root_x = rng.uniform(10, SIZE - 10)
    height = rng.uniform(0.45, 0.97) * SIZE
    lean = rng.uniform(-0.45, 0.45) * height        # How far the tip lies to the side of the root.
    root_color, tip_color = rng.choice(BLADE_COLORS)
    root_color, tip_color = np.array(root_color) / 255, np.array(tip_color) / 255
    steps = int(height * 3)
    for step in range(steps + 1):
        t = step / steps                            # 0 at the root, 1 at the tip.
        x = root_x + lean * t * t
        y = t * height
        width = 2 if t < 0.55 else 1
        color = root_color + (tip_color - root_color) * min(1.0, t * 1.3)
        for dx in range(width):
            column, row = int(x) + dx, int(y)
            if 0 <= column < SIZE and 0 <= row < SIZE:
                rgba[row, column, :3] = color
                rgba[row, column, 3] = 1.0


def main():
    rng = random.Random(11)
    # Rows from the bottom up, as Blender keeps image pixels: row 0 is the bottom edge, where the roots are.
    rgba = np.zeros((SIZE, SIZE, 4), dtype=np.float32)
    for _ in range(26):
        draw_blade(rgba, rng)

    image = bpy.data.images.new("Grass", SIZE, SIZE, alpha=True)
    image.pixels = rgba.ravel()
    image.filepath_raw = TARGET
    image.file_format = "PNG"
    image.save()
    print("GRASS", TARGET)

    # The preview: the texture eight times larger over the dead grass texture tiled behind it (the ground it grows on).
    ground_image = bpy.data.images.load(GROUND)
    gw, gh = ground_image.size
    ground = np.array(ground_image.pixels[:], dtype=np.float32).reshape(gh, gw, 4)
    scale = 8
    big = np.repeat(np.repeat(rgba, scale, axis=0), scale, axis=1)
    background = np.tile(np.repeat(np.repeat(ground, scale // 2, axis=0), scale // 2, axis=1),
                         (math.ceil(SIZE * scale / (gh * scale // 2)), math.ceil(SIZE * scale / (gw * scale // 2)), 1))
    background = background[:SIZE * scale, :SIZE * scale]
    alpha = big[..., 3:4]
    composite = big * alpha + background * (1 - alpha)
    composite[..., 3] = 1.0
    side_by_side = np.concatenate([composite, np.where(alpha > 0, big, 0.12) * [1, 1, 1, 0] + [0, 0, 0, 1]], axis=1)
    os.makedirs(os.path.dirname(PREVIEW), exist_ok=True)
    preview = bpy.data.images.new("GrassPreview", side_by_side.shape[1], side_by_side.shape[0], alpha=True)
    preview.pixels = side_by_side.ravel()
    preview.filepath_raw = PREVIEW
    preview.file_format = "PNG"
    preview.save()
    print("PREVIEW", PREVIEW)


main()
