# Makes the small pictures of the pages of the options: the ornament beside the title of a page (a line with thorns, a
# diamond and a dot, "thorns and diamond") and the arrow of a carousel. Both white on transparency: the interface
# colors them (image-color in Options.rcss). Drawn from distances to their shapes with numpy (no render): every pixel
# is as covered as its distance to the edge says, which smooths the edges. Blender only for its Python, numpy and the
# saving of the picture.
#
# Run from the repository root:
#   blender -b --python Tools/Blender/MakeOptionsPictures.py
# Writes Assets/UI/Images/OptionsOrnament.png (540 x 96, pointing right: the diamond at its right end; shown 259 x 46 dp
# left of the title, and flipped right of it) and Assets/UI/Images/OptionsArrow.png (64 x 64, pointing right).

import os

import bpy
import numpy

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
IMAGES = os.path.join(ROOT, "Assets", "UI", "Images")


def segment_distance(x, y, start, end):
    """The distance of every point (x, y) to the segment from start to end."""
    ax, ay = start
    bx, by = end
    dx, dy = bx - ax, by - ay
    # How far along the segment the nearest point is, 0..1.
    t = numpy.clip(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy), 0.0, 1.0)
    return numpy.hypot(x - (ax + t * dx), y - (ay + t * dy))


def coverage(distance, pixel):
    """How much of a pixel a shape covers, from the distance to its edge (negative inside), in units of the drawing:
    full one half pixel inside the edge, none one half pixel outside."""
    return numpy.clip(0.5 - distance / pixel, 0.0, 1.0)


def save(alpha, path):
    """White with this alpha (rows from the top), as RGBA (Blender keeps rows from the bottom)."""
    height, width = alpha.shape
    pixels = numpy.ones((height, width, 4), dtype=numpy.float32)
    pixels[..., 3] = alpha
    image = bpy.data.images.new(os.path.basename(path), width, height, alpha=True)
    image.pixels = pixels[::-1].ravel()
    image.filepath_raw = path
    image.file_format = "PNG"
    image.save()
    print("Written", path)


def make_ornament():
    # The drawing is 225 x 40 units (x -5..220, y -20..20), 2.4 pixels a unit.
    width, height = 540, 96
    pixel = 225.0 / width
    x = -5.0 + (numpy.arange(width) + 0.5) * pixel
    y = -20.0 + (numpy.arange(height) + 0.5) * pixel
    x, y = numpy.meshgrid(x, y)

    # The line, 2.5 units thick.
    alpha = coverage(segment_distance(x, y, (0, 0), (150, 0)) - 1.25, pixel)
    # Thorns along it: four pairs of short strokes slanting back from the diamond, 2 units thick.
    for base in (30, 60, 90, 120):
        for side in (-1, 1):
            thorn = segment_distance(x, y, (base, 0), (base + 8, 7 * side)) - 1.0
            alpha = numpy.maximum(alpha, coverage(thorn, pixel))
    # The diamond, 40 units long and 18 high, centered at x 170: |dx| / 20 + |dy| / 9 <= 1. That sum is not a distance;
    # multiplied by the half height over the length of the side's normal it becomes close to one near the edge.
    diamond = (numpy.abs(x - 170) / 20 + numpy.abs(y) / 9 - 1) * (20 * 9 / numpy.hypot(20, 9))
    alpha = numpy.maximum(alpha, coverage(diamond, pixel))
    # The dot beyond it.
    alpha = numpy.maximum(alpha, coverage(numpy.hypot(x - 205, y) - 3.5, pixel))
    save(alpha, os.path.join(IMAGES, "OptionsOrnament.png"))


def make_arrow():
    # A triangle in a box of 32 units, 2 pixels a unit: corners (4, 2), (28, 16), (4, 30).
    size = 64
    pixel = 32.0 / size
    coordinates = (numpy.arange(size) + 0.5) * pixel
    x, y = numpy.meshgrid(coordinates, coordinates)
    corners = [(4, 2), (28, 16), (4, 30)]
    # Inside the triangle: on the inner side of all three edges. The distance to it, inside negative: the largest of the
    # signed distances to the lines of its edges (exact enough near the edges, where the smoothing happens).
    signed = []
    for index in range(3):
        (ax, ay), (bx, by) = corners[index], corners[(index + 1) % 3]
        nx, ny = by - ay, -(bx - ax)
        length = numpy.hypot(nx, ny)
        signed.append(((x - ax) * nx + (y - ay) * ny) / length)
    save(coverage(numpy.maximum.reduce(signed), pixel), os.path.join(IMAGES, "OptionsArrow.png"))


make_ornament()
make_arrow()
