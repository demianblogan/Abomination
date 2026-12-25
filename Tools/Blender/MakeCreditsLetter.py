# Makes the picture of the old letter the Credits of the main menu are written on: a yellowed sheet with torn, burnt
# edges, stains of damp, darker toward its edges, with a soft shadow round it on transparency. Drawn from noise with
# numpy (no render): Blender only for its Python, numpy and the saving of the picture.
#
# Run from the repository root:
#   blender -b --python Tools/Blender/MakeCreditsLetter.py -- [<output.png>]
# Writes Assets/UI/Images/CreditsLetter.png by default: 1590 x 974, 1.5 times the size of the letter on a 1080p screen
# (1060 x 649 dp, see MainMenu.rcss), so it stays sharp on larger screens.
# Writes the sheet of the letters of the story too, beside it (LetterSheet.png, see Letters.rcss): the same paper turned
# upright, a little lighter, 1200 x 1470 (800 x 980 dp).

import os
import sys

import bpy
import numpy

ARGUMENTS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUTPUT = ARGUMENTS[0] if ARGUMENTS else os.path.join(ROOT, "Assets", "UI", "Images", "CreditsLetter.png")

WIDTH, HEIGHT = 1590, 974
SHEET_SIZE = (1200, 1470)
SHEET_BRIGHTNESS = 1.12
# Every measure below is in pixels of a picture 2288 wide (where the look was chosen) and scaled to this one.
SCALE = WIDTH / 2288.0

# A fixed seed: the same picture every run.
RANDOM = numpy.random.default_rng(7)


def upsample(grid, width, height):
    """A small grid of random values stretched over width x height pixels, blended smoothly between its points
    (value noise: smoothstep between the 4 nearest points)."""
    grid_height, grid_width = grid.shape
    ys = numpy.linspace(0, grid_height - 1, height)
    xs = numpy.linspace(0, grid_width - 1, width)
    y0 = numpy.floor(ys).astype(int)
    x0 = numpy.floor(xs).astype(int)
    y1 = numpy.minimum(y0 + 1, grid_height - 1)
    x1 = numpy.minimum(x0 + 1, grid_width - 1)
    fy = ys - y0
    fx = xs - x0
    fy = fy * fy * (3 - 2 * fy)
    fx = fx * fx * (3 - 2 * fx)
    top = grid[y0][:, x0] + (grid[y0][:, x1] - grid[y0][:, x0]) * fx
    bottom = grid[y1][:, x0] + (grid[y1][:, x1] - grid[y1][:, x0]) * fx
    return top + (bottom - top) * fy[:, None]


def fbm(cells, octaves):
    """Fractal noise 0..1: octaves of value noise, the first cells across, each twice as fine and half as strong."""
    value = numpy.zeros((HEIGHT, WIDTH))
    amplitude = 0.5
    for _ in range(octaves):
        grid = RANDOM.random((int(cells * HEIGHT / WIDTH) + 2, cells + 2))
        value += amplitude * upsample(grid, WIDTH, HEIGHT)
        cells *= 2
        amplitude *= 0.5
    return value


def main():
    ys, xs = numpy.mgrid[0:HEIGHT, 0:WIDTH].astype(float)
    margin = 70 * SCALE

    # How far a pixel is inside the sheet: the distance to its nearest edge, made ragged by noise (torn paper).
    edge = numpy.minimum.reduce([xs - margin, WIDTH - margin - xs, ys - margin, HEIGHT - margin - ys])
    edge += (fbm(10, 6) - 0.5) * 110 * SCALE
    alpha = numpy.clip(edge / (3 * SCALE), 0, 1)
    burn = numpy.clip(edge / (45 * SCALE), 0, 1)  # 0 at the edge (charred) .. 1 inside

    # The paper: yellowed, with large stains and fine fibres.
    stain = fbm(4, 5)
    fibre = fbm(60, 3)
    paper = numpy.array([0.60, 0.52, 0.36])[:, None, None] * (0.78 + 0.35 * stain) * (0.95 + 0.1 * fibre)

    # Darker toward the edges, across and down apart (the distance to the nearest edge alone makes creases on the
    # diagonals of the corners).
    ragged = (fbm(10, 6) - 0.5) * 60 * SCALE
    across = numpy.minimum(xs - margin, WIDTH - margin - xs) + ragged
    down = numpy.minimum(ys - margin, HEIGHT - margin - ys) + ragged
    tone = numpy.clip(across / (420 * SCALE), 0, 1) ** 0.6 * numpy.clip(down / (300 * SCALE), 0, 1) ** 0.6
    paper = paper * (0.3 + 0.7 * tone)

    # Black char at the very edge, browning into the paper.
    char = numpy.array([0.06, 0.035, 0.02])[:, None, None]
    color = char + (paper - char) * burn ** 0.6

    # A few blots of damp.
    blots = numpy.clip((fbm(3, 4) - 0.62) * 6, 0, 1)
    color = color * (1 - 0.25 * blots) * 1.25

    # A soft shadow round the sheet, outside its edge: black, so the color is the paper's share of it.
    shadow = numpy.clip((edge + 60 * SCALE) / (60 * SCALE), 0, 1) ** 2 * 0.75
    total_alpha = alpha + shadow * (1 - alpha)
    color = numpy.clip(color * alpha / numpy.maximum(total_alpha, 1e-4), 0, 1)

    # Blender's pictures go from the bottom row up.
    pixels = numpy.concatenate([color, total_alpha[None]], axis=0).transpose(1, 2, 0)[::-1]
    picture = bpy.data.images.new("CreditsLetter", WIDTH, HEIGHT, alpha=True)
    picture.pixels = pixels.astype(numpy.float32).ravel()
    picture.filepath_raw = OUTPUT
    picture.file_format = "PNG"
    picture.save()
    print("LETTER", OUTPUT)

    # The sheet of the letters of the story: a quarter turn clockwise (counterclockwise here, the rows being upside down).
    sheet = numpy.rot90(pixels, 1).copy()
    sheet[..., :3] = numpy.clip(sheet[..., :3] * SHEET_BRIGHTNESS, 0, 1)
    upright = bpy.data.images.new("LetterSheet", HEIGHT, WIDTH, alpha=True)
    upright.pixels = sheet.astype(numpy.float32).ravel()
    upright.scale(*SHEET_SIZE)
    upright.filepath_raw = os.path.join(os.path.dirname(OUTPUT), "LetterSheet.png")
    upright.file_format = "PNG"
    upright.save()
    print("SHEET", upright.filepath_raw)


main()
