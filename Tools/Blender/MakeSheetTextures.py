# Cuts textures out of a concept sheet generated with ChatGPT (a grid of tiles) and makes them seamless.
#
# The tiles of a sheet look seamless but are not: their opposite edges do not match, so a wall made of them shows a
# line at every repeat. Each tile is made seamless at full size before it is shrunk: a band of `blend` pixels at its
# far edge is cut off, and cross-faded into the band at its near edge, so the last row before the cut flows into the
# first row of the next repeat. (Row k of the near band becomes a mix of the cut-off row and row k, going from all
# cut-off at k = 0 to all its own at k = blend.) Trims repeat only across, so only across; pictures (a door, a window,
# the face of a headstone) do not repeat at all.
#
# Run from the repository root, with the name of the sheet (see SHEETS):
#   blender -b --python Tools/Blender/MakeSheetTextures.py -- <sheet name> <sheet.png> <output folder> <preview.png>

import os
import sys

import bpy
import numpy as np

SIZE = 64

# The sheets. For each: its tiles (name, column and row on the sheet, which ways the texture repeats, and optionally
# the part of the tile to use, x0 y0 x1 y1 in pixels of the cut-out square, stretched to the whole texture), where the
# columns and rows are (the left and top of each inside the dark lines between them) and the size cut out of each.
SHEETS = {
    # The chapel (0.4), 1448 x 1086.
    "chapel": {
        "tiles": [
            ("Wall_MossyBlocks", 0, 0, "both"), ("Wall_GothicNiches", 1, 0, "both"),
            ("Wall_CrackedPlaster", 2, 0, "both"), ("Wall_RottenPlanks", 3, 0, "both"), ("Floor_Mud", 1, 1, "both"),
            ("Floor_MossyFlagstone", 2, 1, "both"), ("Trim_Arches", 0, 2, "across"), ("Trim_IronBand", 1, 2, "across"),
            ("Door_Chapel", 2, 2, "none"), ("Window_Chapel", 3, 2, "none"),
        ],
        "columns": [12, 372, 733, 1098], "rows": [6, 371, 729], "crop": 340,
    },
    # The graveyard and the grounds around the chapel (0.5), 1448 x 1086. Its "wrought iron" came out as a picture of a
    # fence on black: only the rust of one bar (between the rails) is used, as the material of bars made of brushes.
    "graveyard": {
        "tiles": [
            ("Floor_GraveEarth", 0, 0, "both"), ("Floor_DeadGrass", 1, 0, "both"), ("Floor_Gravel", 2, 0, "both"),
            ("Floor_Cobblestones", 3, 0, "both"), ("Stone_LichenGranite", 0, 1, "both"),
            ("Wall_DirtyMarble", 1, 1, "both"), ("Metal_RustyIron", 2, 1, "both", (229, 140, 240, 250)),
            ("Wood_WeatheredBoards", 3, 1, "both"), ("Cloth_Sackcloth", 0, 2, "both"), ("Floor_Straw", 1, 2, "both"),
            ("Stone_Limestone", 2, 2, "both"), ("Grave_Headstone", 3, 2, "none"),
        ],
        "columns": [12, 373, 734, 1096], "rows": [12, 373, 734], "crop": 340,
    },
    # The outside of the chapel and the props of the courtyard (0.5), 1448 x 1086: the sandstone of the chapel, its
    # cornice and plinth, a leaf of its doors and a stained glass window (pictures), burnt wood and ash for the pyre,
    # canvas, bark, dark beams and rubble.
    "exterior": {
        "tiles": [
            ("Wall_SandstoneAshlar", 0, 0, "both"), ("Wall_WeatheredAshlar", 1, 0, "both"),
            ("Trim_GothicCornice", 2, 0, "across"), ("Stone_DarkPlinth", 3, 0, "both"), ("Door_Leaf", 0, 1, "none"),
            ("Window_StainedGlass", 1, 1, "none"), ("Wood_Charred", 2, 1, "both"), ("Floor_AshEmbers", 3, 1, "both"),
            ("Cloth_FadedCanvas", 0, 2, "both"), ("Bark_DeadTree", 1, 2, "both"), ("Wood_DarkBeams", 2, 2, "both"),
            ("Floor_Rubble", 3, 2, "both"),
            # The planks of the leaf alone, for leaves of any shape with straps of brushes: the band between its middle
            # and its lower strap, clear of the hinges and the ring, 185 x 58 pixels stretched to a square (so 3.2 times
            # higher than it was: the level squeezes it back, see ChapelShell.AddOpenLeaf).
            ("Door_Planks", 0, 1, "both", (75, 192, 260, 250)),
        ],
        "columns": [6, 367, 729, 1091], "rows": [5, 367, 728], "crop": 350,
    },
}

# How much of a tile is cross-faded at its seam (pixels of the sheet, about 3 of the final texture).
BLEND = 16


def load_rgb(path):
    image = bpy.data.images.load(path)
    width, height = image.size
    # Blender keeps rows from the bottom; flipped here so row 0 is the top, like the sheet.
    pixels = np.array(image.pixels[:], dtype=np.float32).reshape(height, width, 4)[::-1, :, :3]
    return pixels


def make_seamless_rows(tile, blend):
    """Seamless from bottom to top: the last `blend` rows are cut off and faded into the first ones."""
    height = tile.shape[0]
    body = tile[: height - blend].copy()
    cut = tile[height - blend:]
    weights = (np.arange(blend, dtype=np.float32) / blend)[:, None, None]
    body[:blend] = cut * (1.0 - weights) + body[:blend] * weights
    return body


def find_period_rows(tile, blend):
    """The height at which the tile repeats itself best: the cut where the rows just after it look most like the
    first rows. Patterns (blocks, arches, rivets) repeat every so many pixels; cutting there keeps them whole, so only
    a narrow band has to be faded."""
    height = tile.shape[0]
    best, best_difference = height - blend, float("inf")
    for cut in range(int(height * 0.6), height - blend + 1):
        difference = float(np.mean((tile[cut:cut + blend] - tile[:blend]) ** 2))
        if difference < best_difference:
            best, best_difference = cut, difference
    return best


def make_seamless_rows_at_period(tile, blend):
    """Cut at the period of the pattern (plus the band faded into the start), then fade only that band."""
    cut = find_period_rows(tile, blend)
    return make_seamless_rows(tile[: cut + blend], blend)


def shrink(tile):
    """Area average down to SIZE x SIZE (blocks of pixels averaged, with fractional edges by repeating first)."""
    height, width = tile.shape[:2]
    # Repeat every pixel SIZE times, then average blocks of height x width: exact area averaging for any size.
    rows = np.repeat(tile, SIZE, axis=0).reshape(SIZE, height, width, 3).mean(axis=1)
    return np.repeat(rows, SIZE, axis=1).reshape(SIZE, SIZE, width, 3).mean(axis=2)


def save_rgb(pixels, path):
    height, width = pixels.shape[:2]
    image = bpy.data.images.new(os.path.basename(path), width, height, alpha=False)
    rgba = np.concatenate([pixels[::-1], np.ones((height, width, 1), dtype=np.float32)], axis=2)
    image.pixels = rgba.ravel()
    image.filepath_raw = path
    image.file_format = "PNG"
    image.save()


def stretch(part, size):
    """Nearest-pixel resample of a part of a tile to size x size, so it is made seamless like a whole tile."""
    height, width = part.shape[:2]
    rows = (np.arange(size) * height // size).clip(0, height - 1)
    columns = (np.arange(size) * width // size).clip(0, width - 1)
    return part[rows][:, columns]


def main():
    arguments = sys.argv[sys.argv.index("--") + 1:]
    sheet_name, sheet_path, output, preview_path = arguments
    layout = SHEETS[sheet_name]
    columns, rows, crop = layout["columns"], layout["rows"], layout["crop"]
    sheet = load_rgb(sheet_path)
    tiles = []
    for entry in layout["tiles"]:
        name, column, row, repeats = entry[:4]
        tile = sheet[rows[row]:rows[row] + crop, columns[column]:columns[column] + crop]
        if len(entry) > 4:
            x0, y0, x1, y1 = entry[4]
            tile = stretch(tile[y0:y1, x0:x1], crop)
        if repeats in ("both", "across"):
            tile = make_seamless_rows_at_period(tile.transpose(1, 0, 2), BLEND).transpose(1, 0, 2)
        if repeats == "both":
            tile = make_seamless_rows_at_period(tile, BLEND)
        small = shrink(tile)
        save_rgb(small, os.path.join(output, name + ".png"))
        tiles.append((small, repeats))
        print("TEXTURE", name, repeats)

    # The preview: every repeating texture repeated 3 x 3 (to show its seams), pixels shown 2 x; a picture (a door, a
    # window) is used once in the game, so it is shown once, its pixels 6 x, the same size. Five in a row (the last
    # row filled up with black).
    cells = []
    for small, repeats in tiles:
        if repeats == "none":
            cells.append(np.repeat(np.repeat(small, 6, axis=0), 6, axis=1))
        else:
            tiled = np.tile(small, (3, 3, 1))
            cells.append(np.repeat(np.repeat(tiled, 2, axis=0), 2, axis=1))
    while len(cells) % 5 != 0:
        cells.append(np.zeros_like(cells[0]))
    rows = [np.concatenate(cells[index:index + 5], axis=1) for index in range(0, len(cells), 5)]
    save_rgb(np.concatenate(rows, axis=0), preview_path)


main()
