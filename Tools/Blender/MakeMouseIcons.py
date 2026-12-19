# Makes the small mice of the KEY BINDINGS of the options: a mouse drawn as an outline, with the button a cell stands for
# filled with the red of blood (the left, the right, the middle one, or a side one). Drawn from distances to their shapes
# with numpy (no render), like MakeOptionsPictures.py: every pixel is as covered as its distance to the edge says, which
# smooths the edges. The colors are in the pictures (two of them, so the interface cannot tint them as one).
#
# Run from the repository root:
#   blender -b --python Tools/Blender/MakeMouseIcons.py
# Writes Assets/UI/Images/MouseLeft.png, MouseRight.png, MouseMiddle.png and MouseSide.png (72 x 104 each: the mouse is
# drawn on a grid of 18 x 26 units, 4 pixels a unit; shown 18 x 26 dp).

import os

import bpy
import numpy

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
IMAGES = os.path.join(ROOT, "Assets", "UI", "Images")

SCALE = 4
WIDTH, HEIGHT = 18, 26

# The light of the outline (the color of the text of the menu) and the red of the button (the filled diamonds).
OUTLINE = numpy.array([0xd8, 0xd2, 0xc4]) / 255.0
BUTTON = numpy.array([0xb8, 0x44, 0x3a]) / 255.0


def rounded_box_distance(x, y, left, top, right, bottom, radius):
    """The signed distance to a box with rounded corners (negative inside)."""
    cx, cy = (left + right) * 0.5, (top + bottom) * 0.5
    hx, hy = (right - left) * 0.5 - radius, (bottom - top) * 0.5 - radius
    qx, qy = numpy.abs(x - cx) - hx, numpy.abs(y - cy) - hy
    outside = numpy.hypot(numpy.maximum(qx, 0.0), numpy.maximum(qy, 0.0))
    return outside + numpy.minimum(numpy.maximum(qx, qy), 0.0) - radius


def coverage(distance):
    """How much of a pixel a shape covers, from the distance to its edge in units: full half a pixel inside."""
    return numpy.clip(0.5 - distance * SCALE, 0.0, 1.0)


def draw(button):
    # The middle of every pixel, in units, rows from the top.
    ys, xs = numpy.mgrid[0:HEIGHT * SCALE, 0:WIDTH * SCALE]
    x = (xs + 0.5) / SCALE
    y = (ys + 0.5) / SCALE

    body = rounded_box_distance(x, y, 1.0, 1.0, 17.0, 25.0, 8.0)
    # The outline: a band 2 units wide along the edge of the body; the line between the buttons and under them.
    outline = coverage(numpy.abs(body) - 1.0)
    outline = numpy.maximum(outline, coverage(numpy.maximum(numpy.abs(x - 9.0) - 1.0, y - 10.0)) * (body < 0))
    outline = numpy.maximum(outline, coverage(numpy.abs(y - 10.0) - 1.0) * (body < 0))

    # The button lit, inside the outline.
    inside = body + 1.0
    if button == "Left":
        lit = coverage(numpy.maximum.reduce([inside, x - 8.0, y - 9.0]))
    elif button == "Right":
        lit = coverage(numpy.maximum.reduce([inside, 10.0 - x, y - 9.0]))
    elif button == "Middle":
        lit = coverage(rounded_box_distance(x, y, 7.0, 3.0, 11.0, 9.0, 2.0))
        outline = outline * (1.0 - lit)
    else:
        # A side button: a bar on the left side of the body, a little out of it.
        lit = coverage(rounded_box_distance(x, y, 0.0, 12.0, 4.0, 19.0, 1.0))
        outline = outline * (1.0 - lit)

    alpha = numpy.maximum(outline, lit)
    share = numpy.where(alpha > 0.0, lit / numpy.maximum(alpha, 1e-6), 0.0)
    color = OUTLINE[None, None, :] * (1.0 - share[..., None]) + BUTTON[None, None, :] * share[..., None]

    pixels = numpy.concatenate([color, alpha[..., None]], axis=2).astype(numpy.float32)
    # Blender keeps rows from the bottom.
    pixels = pixels[::-1]
    image = bpy.data.images.new("Mouse" + button, WIDTH * SCALE, HEIGHT * SCALE, alpha=True)
    image.pixels.foreach_set(pixels.ravel())
    image.filepath_raw = os.path.join(IMAGES, "Mouse" + button + ".png")
    image.file_format = "PNG"
    image.save()


for name in ("Left", "Right", "Middle", "Side"):
    draw(name)
