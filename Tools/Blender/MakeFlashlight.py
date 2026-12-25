# Makes the flashlight to be found (see Gameplay/Pickups/PickupKinds.cpp): a tin one of the thirties, as the ribbed lamps of
# two fat cells were. A tube of black enamel with ribs along it, worn down to the brass; the head, the ring of the glass
# and the cap at the foot of tarnished nickel; a slide switch with a red button; a ring to hang it by.
# Low-poly and pixelated like the other things, with an atlas of its own; the builder and the painters are those of
# MakePickups.py.
#
# Run from the repository root:
#   blender -b --python Tools/Blender/MakeFlashlight.py -- [--install]
# Writes Flashlight.glb to Build/Pickups, to be looked at first, or with --install to Assets/Models/Pickups. A picture of
# it: ShowFlashlight.py.

import math
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.join(os.getcwd(), "Tools", "Blender"))
sys.dont_write_bytecode = True
import MakePickups as base  # noqa: E402

TILE = base.TILE
X, Y = base.X, base.Y
rng = base.rng


def full(value):
    return np.full((TILE, TILE), value)


def nickel(ribs=0, dents=0.05):
    """Old nickel: dull, spotted with tarnish, brass showing at the edges; ribs: a groove every so many columns, for the
    fingers."""
    brightness = 1.0 + dents * base.noise(8) + rng.normal(0.0, 0.035, (TILE, TILE))
    result = base.paint((0.50, 0.49, 0.44), brightness)
    spots = np.clip(base.noise(16) * 0.5 + base.noise(8) * 0.4 - 0.45, 0.0, 1.0)
    result = base.blend(result, base.paint((0.22, 0.20, 0.14), brightness), 0.75 * spots)
    worn = (base.edge_dirt(2.5) < 0.45) & (rng.random((TILE, TILE)) < 0.5)
    result = np.where(worn[..., None], base.paint((0.50, 0.37, 0.15), brightness), result)
    height = np.zeros((TILE, TILE))
    if ribs:
        groove, crest = X % ribs == 0, X % ribs == ribs // 2
        result = np.where(groove[..., None], result * 0.62, np.where(crest[..., None], result * 1.10, result))
        height = np.where(groove, -1.0, 0.4)
    return np.clip(result, 0, 1), height, 0.34 + 0.45 * spots, 0.75 * (1.0 - spots)


def enamel():
    """The tube: black enamel over brass, a rib every four columns along it. The crests are rubbed by the hand."""
    rib = X % 4
    brightness = 1.0 + 0.10 * base.noise(8) + rng.normal(0.0, 0.05, (TILE, TILE))
    shade = np.choose(rib, (0.45, 0.95, 1.55, 1.05))
    result = base.paint((0.115, 0.12, 0.095), brightness * shade)
    rubbed = (base.noise(8) * 0.55 + base.noise(16) * 0.35 + rng.normal(0.0, 0.35, (TILE, TILE))) > 0.72
    # Most of it on the crests, never in the grooves, and all along both ends of the tube.
    ends = (np.minimum(Y, TILE - 1 - Y) < 2) & (rng.random((TILE, TILE)) < 0.55)
    brass = ((rubbed & (rib >= 2)) | ends) & (rib != 0)
    result = np.where(brass[..., None], base.paint((0.52, 0.37, 0.14), brightness * np.where(rib == 2, 1.1, 0.8)), result)
    return (np.clip(result, 0, 1), np.choose(rib, (-1.0, 0.0, 0.8, 0.0)), np.where(brass, 0.38, 0.50),
            np.where(brass, 0.7, 0.05))


def lens():
    """The glass from the front: the bulb in the middle, the rings of the reflector around it, darker between, the light of
    a window on the glass."""
    dx, dy = X - 15.5, Y - 15.5
    radius = np.sqrt(dx ** 2 + dy ** 2)
    angle = np.arctan2(dy, dx)
    # A reflector is bright on two sides and dark on the other two.
    brightness = 0.85 + 0.25 * np.cos(2.0 * (angle + 0.7)) + 0.10 * np.where(radius.astype(int) % 3 == 0, -1.0, 1.0)
    result = base.paint((0.92, 0.84, 0.58), brightness)
    result = np.where((radius > 13.0)[..., None], result * 0.45, result)
    result = np.where(((radius > 3.0) & (radius < 4.6))[..., None], np.array((0.16, 0.13, 0.08)), result)
    result = np.where((radius <= 3.0)[..., None], np.array((0.95, 0.78, 0.42)), result)
    result = np.where((radius <= 1.5)[..., None], np.array((1.0, 0.95, 0.76)), result)
    streak = (np.abs(dx + 6.5 + dy * 0.35) < 1.1) & (dy > -9) & (dy < 1)
    result = np.where(streak[..., None], result * 0.35 + 0.62, result)
    return np.clip(result, 0, 1), np.zeros((TILE, TILE)), full(0.12), full(0.35)


def button():
    """The red button of the switch, ribbed for the thumb."""
    result = base.paint((0.42, 0.055, 0.035), np.where(Y % 8 < 2, 0.5, np.where(Y % 8 == 2, 1.35, 1.0)) +
                        rng.normal(0.0, 0.05, (TILE, TILE)))
    return result, np.where(Y % 8 < 2, -1.0, 0.3), full(0.55), full(0.0)


def dark():
    return base.paint((0.06, 0.06, 0.05), 1.0 + 0.1 * base.noise(8)), full(0.0), full(0.8), full(0.0)


PAINTERS = {"Nickel": nickel, "Cap": lambda: nickel(ribs=4), "Enamel": enamel, "Lens": lens, "Button": button, "Dark": dark}


def make_flashlight(material):
    """Built standing on its cap (the axis is Z), then laid down, the head a little up, so both its ends are seen as it
    turns."""
    model = base.Builder("Flashlight", material)
    segments = 16
    # The cap: rounded, ribbed around.
    model.lathe([(0.0, 0.0), (0.020, 0.0), (0.029, 0.005)], segments, ["Nickel"] * 2, wraps=2)
    model.lathe([(0.029, 0.005), (0.0315, 0.009), (0.0315, 0.033), (0.0285, 0.036)], segments, ["Cap"] * 3, wraps=2)
    # The tube.
    model.lathe([(0.0285, 0.036), (0.0285, 0.158)], segments, ["Enamel"], wraps=2)
    # The collar, the flaring head, the ring that holds the glass.
    model.lathe([(0.0285, 0.158), (0.034, 0.160), (0.034, 0.170), (0.0305, 0.173)], segments, ["Cap"] * 3, wraps=2)
    model.lathe([(0.0305, 0.173), (0.033, 0.184), (0.041, 0.200), (0.049, 0.212)], segments, ["Nickel"] * 3, wraps=2)
    model.lathe([(0.049, 0.212), (0.055, 0.214), (0.055, 0.234), (0.052, 0.238), (0.047, 0.238)], segments, ["Cap"] * 4,
                wraps=2)
    model.lathe([(0.047, 0.238), (0.046, 0.230)], segments, ["Dark"], wraps=2)
    for index in range(segments):
        points = [(2.0 * math.pi * step / segments, radius) for step, radius in
                  ((index, 0.046), (index + 1, 0.046), (index, 0.0))]
        model.face([Vector((math.sin(a) * r, -math.cos(a) * r, 0.230)) for a, r in points], "Lens",
                   [(0.5 + 0.49 * math.sin(a) * r / 0.046, 0.5 - 0.49 * math.cos(a) * r / 0.046) for a, r in points])

    # The switch: a plate along the tube with a red button that slides on it.
    model.box((0.0, -0.0295, 0.112), (0.019, 0.007, 0.062), "Nickel", part=0.7)
    model.box((0.0, -0.0345, 0.120), (0.013, 0.008, 0.021), "Button", part=1.0)

    # The ring of the cap: a small staple and a loop of wire hanging from it.
    model.box((0.0, 0.0, -0.003), (0.010, 0.016, 0.008), "Nickel", part=0.4)
    count, loop, wire = 10, 0.017, 0.0042
    for index in range(count):
        angle = 2.0 * math.pi * (index + 0.5) / count
        matrix = Matrix.Rotation(angle, 4, "X") @ Matrix.Translation((0.0, 0.0, loop))
        middle = Vector((0.0, 0.0, -0.005 - loop))
        model.box(middle, (wire, 2.0 * loop * math.tan(math.pi / count) + wire * 0.5, wire), "Nickel", matrix=matrix,
                  part=0.25)

    obj = model.finish()
    # The axis along X, the head to the right and up, the switch turned halfway between the front and the top.
    obj.data.transform(Matrix.Rotation(math.radians(-24.0), 4, "Y") @ Matrix.Rotation(math.radians(90.0), 4, "Y") @
                       Matrix.Rotation(math.radians(-40.0), 4, "Z"))
    points = [vertex.co for vertex in obj.data.vertices]
    middle = Vector([(min(p[axis] for p in points) + max(p[axis] for p in points)) / 2.0 for axis in range(3)])
    obj.data.transform(Matrix.Translation(-middle))
    return obj


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    os.makedirs(base.OUTPUT, exist_ok=True)
    base.PAINTERS = PAINTERS
    base.REGIONS = {name: (*divmod(index, base.TILES_PER_ROW), 1, 1) for index, name in enumerate(PAINTERS)}
    # One row of tiles is enough.
    base.TILE_ROWS = 1
    base.ATLAS_SIZE = (TILE, base.TILES_PER_ROW * TILE)
    base.export(make_flashlight(base.make_material()))


main()
