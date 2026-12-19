# Makes the soft masks the title of the main menu is drawn with (see Shaders/MenuTitle.frag) from its picture (made by
# MakeMainTitle.py), so the shader only reads them instead of blurring the letters itself, which shows every sample as a
# separate copy of the letters:
#   red   - the outline: the letters grown by about 14 pixels of the picture (8 on a 1080p screen), with a soft edge;
#   green - the glow of fire: the letters blurred over some 22 pixels of the picture (a Gaussian, nearly), 1 at its most.
# Opaque (alpha 1 everywhere): the masks are data, and the game makes their smaller mipmap levels as for any picture.
#
# Run from the repository root, after MakeMainTitle.py:
#   blender -b --python Tools/Blender/MakeMainTitleGlow.py -- [<title.png> [<output.png>]]
# By default reads Assets/UI/Images/MainTitle.png and writes Assets/UI/Images/MainTitleGlow.png.

import os
import sys

import bpy
import numpy

ARGUMENTS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
IMAGES = os.path.join(ROOT, "Assets", "UI", "Images")
TITLE = ARGUMENTS[0] if ARGUMENTS else os.path.join(IMAGES, "MainTitle.png")
OUTPUT = ARGUMENTS[1] if len(ARGUMENTS) > 1 else os.path.join(IMAGES, "MainTitleGlow.png")


def box_blur(values, radius, axis):
    """The average of the 2 * radius + 1 values round every value along the axis, by a running sum: the sum over a
    window is the difference of two running sums. Values beyond the edges count as 0."""
    padded = numpy.pad(values, [(radius + 1, radius) if a == axis else (0, 0) for a in range(values.ndim)])
    sums = numpy.cumsum(padded, axis=axis)
    count = values.shape[axis]
    upper = numpy.take(sums, numpy.arange(2 * radius + 1, 2 * radius + 1 + count), axis=axis)
    lower = numpy.take(sums, numpy.arange(0, count), axis=axis)
    return (upper - lower) / (2 * radius + 1)


def gaussian_blur(values, radius):
    """Three box blurs one after another, across and down, are nearly a Gaussian blur (its sigma about the radius), and
    cost the same at any radius."""
    for _ in range(3):
        values = box_blur(values, radius, 1)
        values = box_blur(values, radius, 0)
    return values


def main():
    picture = bpy.data.images.load(TITLE)
    width, height = picture.size
    alpha = numpy.array(picture.pixels[:], dtype=numpy.float32).reshape(height, width, 4)[:, :, 3]

    # The outline: the letters blurred, then made 6 times as strong, so the blur reaching beyond the edge of a letter
    # becomes solid near it (about 12 pixels of the picture) and fades out further away.
    outline = numpy.clip(gaussian_blur(alpha, 12) * 6.0, 0.0, 1.0)

    # The glow: the letters blurred wide, scaled so its brightest point is 1.
    glow = gaussian_blur(alpha, 22)
    glow /= max(float(glow.max()), 1e-6)

    masks = numpy.zeros((height, width, 4), dtype=numpy.float32)
    masks[:, :, 0] = outline
    masks[:, :, 1] = glow
    masks[:, :, 3] = 1.0

    # is_data: the numbers are written as they are, not converted as colors.
    output = bpy.data.images.new("MainTitleGlow", width, height, alpha=True, is_data=True)
    output.pixels = masks.ravel()
    output.filepath_raw = OUTPUT
    output.file_format = "PNG"
    output.save()
    print("GLOW", OUTPUT)


main()
