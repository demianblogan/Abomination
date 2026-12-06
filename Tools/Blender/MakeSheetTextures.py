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
    # plinth (its gothic cornice, tile 2 of row 0, is not used), a leaf of its doors (a picture) and its planks, burnt wood and ash for the pyre, canvas, bark,
    # dark beams and rubble. Its stained glass came out orange and is replaced by the sheet "glass".
    "exterior": {
        "tiles": [
            ("Wall_SandstoneAshlar", 0, 0, "both"), ("Wall_WeatheredAshlar", 1, 0, "both"),
            ("Stone_DarkPlinth", 3, 0, "both"), ("Door_Leaf", 0, 1, "none"),
            ("Wood_Charred", 2, 1, "both"), ("Floor_AshEmbers", 3, 1, "both"), ("Cloth_FadedCanvas", 0, 2, "both"),
            ("Bark_DeadTree", 1, 2, "both"), ("Wood_DarkBeams", 2, 2, "both"), ("Floor_Rubble", 3, 2, "both"),
            # The planks of the leaf alone, for leaves of any shape with straps of brushes: the band between its middle
            # and its lower strap, clear of the hinges and the ring, 185 x 58 pixels stretched to a square (3.2 times
            # higher than it was; the grain runs up, so the stretch hardly shows).
            ("Door_Planks", 0, 1, "both", (75, 192, 260, 250)),
        ],
        "columns": [6, 367, 729, 1091], "rows": [5, 367, 728], "crop": 350,
        # The sandstone and the bark came out warm orange and brown, against the green-grey of the level: these tiles
        # are recoloured into the palette of its stone (see recolor).
        "recolor": ["Wall_SandstoneAshlar", "Wall_WeatheredAshlar", "Stone_DarkPlinth", "Bark_DeadTree"],
    },
    # The stained glass of the front windows (0.5), one picture of 1254 x 1254: a corpse on a slab in green glass. Kept
    # at 128 pixels (four times the pixels of the stone), or the body would melt into a few blots; the black around the
    # pointed arch is painted the colour of its iron frame (see fill_background), as the window in the wall is not
    # pointed but stepped, and its corners show more of the picture than the arch.
    "glass": {
        "tiles": [("Window_CorpseGlass", 0, 0, "none")],
        "columns": [0], "rows": [0], "crop": 1254, "size": 128, "background": True,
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

# The stone of the level whose colours recoloured tiles take (textures of Episode 1, found from this script): for a
# sheet whose tiles drift away from the green-grey of the level, listed in its "recolor".
PALETTE = ["Wall_MossyBlocks", "Floor_MossyFlagstone", "Wall_GothicNiches", "Stone_LichenGranite", "Stone_Limestone"]
PALETTE_FOLDER = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Assets", "Textures", "Episode1")
# How far the lightness of a recoloured tile moves to the lightness of the palette (0 keeps its own, 1 takes it).
PALETTE_LIGHTNESS = 0.5


def srgb_to_lab(rgb):
    """sRGB (0..1) to CIE Lab (D65): L the lightness 0..100, a green (-) to red (+), b blue (-) to yellow (+)."""
    linear = np.where(rgb <= 0.04045, rgb / 12.92, ((rgb + 0.055) / 1.055) ** 2.4)
    xyz = linear @ SRGB_TO_XYZ.T / WHITE
    f = np.where(xyz > 0.008856, np.cbrt(xyz), 7.787 * xyz + 16 / 116)
    return np.stack([116 * f[..., 1] - 16, 500 * (f[..., 0] - f[..., 1]), 200 * (f[..., 1] - f[..., 2])], -1)


def lab_to_srgb(lab):
    fy = (lab[..., 0] + 16) / 116
    f = np.stack([fy + lab[..., 1] / 500, fy, fy - lab[..., 2] / 200], -1)
    xyz = np.where(f ** 3 > 0.008856, f ** 3, (f - 16 / 116) / 7.787) * WHITE
    linear = np.clip(xyz @ np.linalg.inv(SRGB_TO_XYZ).T, 0, 1)
    return np.where(linear <= 0.0031308, linear * 12.92, 1.055 * linear ** (1 / 2.4) - 0.055)


SRGB_TO_XYZ = np.array([[0.4124, 0.3576, 0.1805], [0.2126, 0.7152, 0.0722], [0.0193, 0.1192, 0.9505]])
WHITE = np.array([0.9505, 1.0, 1.089])


def recolor(tile, palette_lab):
    """Gives a tile the colours of the palette, keeping its pattern: in Lab, its colour channels a and b are shifted
    and scaled to the mean and spread of the palette's (a pixel as far from the tile's mean as one spread lands one
    spread of the palette away from the palette's mean), and its lightness moves PALETTE_LIGHTNESS of the way to the
    palette's mean lightness. Example: sandstone with b (yellow) 40 +- 10 against stone with b 15 +- 6: a pixel with
    b 50 (one spread above) becomes 21."""
    lab = srgb_to_lab(tile)
    flat, palette = lab.reshape(-1, 3), palette_lab.reshape(-1, 3)
    mean, spread = flat.mean(0), flat.std(0)
    palette_mean, palette_spread = palette.mean(0), palette.std(0)
    result = lab.copy()
    result[..., 0] = lab[..., 0] + (palette_mean[0] - mean[0]) * PALETTE_LIGHTNESS
    for channel in (1, 2):
        result[..., channel] = ((lab[..., channel] - mean[channel]) / max(spread[channel], 1e-3) *
                                palette_spread[channel] + palette_mean[channel])
    return lab_to_srgb(result)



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


def shrink(tile, size=SIZE):
    """Area average down to size x size (blocks of pixels averaged, with fractional edges by repeating first)."""
    height, width = tile.shape[:2]
    if height * size > 64 * 1024:
        # A big picture: repeating its pixels would take gigabytes. It is first resampled (nearest pixel) to the next
        # whole multiple of size, 1254 -> 1280 for 128, which moves nothing by more than a pixel, then whole blocks
        # (10 x 10 there) are averaged.
        block = -(-height // size)
        return stretch(tile, block * size).reshape(size, block, size, block, 3).mean(axis=(1, 3))
    # Repeat every pixel size times, then average blocks of height x width: exact area averaging for any size.
    rows = np.repeat(tile, size, axis=0).reshape(size, height, width, 3).mean(axis=1)
    return np.repeat(rows, size, axis=1).reshape(size, size, width, 3).mean(axis=2)


def dilate(mask):
    """The mask grown by one pixel up, down, left and right."""
    grown = mask.copy()
    grown[1:] |= mask[:-1]
    grown[:-1] |= mask[1:]
    grown[:, 1:] |= mask[:, :-1]
    grown[:, :-1] |= mask[:, 1:]
    return grown


def fill_background(picture):
    """Paints the black background around a picture (a window on black) the colour of the picture's frame.

    The background is the near-black pixels joined to the edge of the image: grown from the edge one pixel at a time
    through near-black pixels only, so the black lead lines inside the frame, cut off from the edge by the lighter
    iron of the frame, stay. The colour is the median of the ring of pixels just outside the background: the frame.
    """
    dark = picture.max(axis=2) < 0.08
    background = np.zeros_like(dark)
    background[0, :] = background[-1, :] = background[:, 0] = background[:, -1] = True
    background &= dark
    while True:
        grown = dilate(background) & dark
        if np.array_equal(grown, background):
            break
        background = grown
    ring = background
    for _ in range(6):
        ring = dilate(ring)
    ring &= ~background
    result = picture.copy()
    result[background] = np.median(picture[ring], axis=0)
    return result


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
    palette_lab = np.concatenate([srgb_to_lab(load_rgb(os.path.join(PALETTE_FOLDER, name + ".png"))).reshape(-1, 3)
                                  for name in PALETTE])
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
        if layout.get("background"):
            tile = fill_background(tile)
        small = shrink(tile, layout.get("size", SIZE))
        if name in layout.get("recolor", []):
            small = recolor(small, palette_lab)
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
