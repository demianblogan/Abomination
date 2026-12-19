# Makes the frame of a question of the menu (SAVE THE CHANGES?): a dark panel the words stand on, its answers at the
# bottom. The game uses the iron one; the others were offered beside it. All three are dark like the bars of the
# loading screen (MakeLoadingBars.py, whose helpers it uses), so the frame holds the eye on the words, not on itself:
#   iron   - a plate of blackened iron, a rolled edge with rivets all round and a line of dull bronze inside it;
#   bronze - an almost black panel in a frame of iron, with plates of dull bronze on its corners;
#   slate  - a tablet of dark slate, its edge bound with a thin band of dull bronze.
# Rendered with Cycles, seen straight from above with an orthographic camera, on transparency.
#
# Run from the repository root:
#   blender -b --python Tools/Blender/MakeWarningFrame.py -- <look> [<output.png>]
# Writes Assets/UI/Images/WarningFrame.png (900 x 480, shown at 720 x 384 dp, see MainMenu.rcss) by default.

import os
import sys

import bpy

ARGUMENTS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
LOOK = ARGUMENTS[0] if len(ARGUMENTS) > 0 else "iron"
FRAME_OUTPUT = ARGUMENTS[1] if len(ARGUMENTS) > 1 else os.path.join(ROOT, "Assets", "UI", "Images", "WarningFrame.png")

# The helpers of the loading bars (make_metal, add_box, add_rivet, render), without running them.
BARS_SCRIPT = os.path.join(ROOT, "Tools", "Blender", "MakeLoadingBars.py")
BARS_TEXT = open(BARS_SCRIPT, encoding="utf-8").read()
# (They set their own OUTPUT and ARGUMENTS paths, hence FRAME_OUTPUT here.)
exec(compile(BARS_TEXT[:BARS_TEXT.index("\nbpy.ops.wm.read_factory_settings")], BARS_SCRIPT, "exec"))

# The sizes in Blender units: 100 pixels of the picture are 1 unit.
WIDTH, HEIGHT = 9.0, 4.8


def make_materials():
    """The metals and the stone of every look."""
    return {
        "iron": make_metal("BlackIron", (0.012, 0.012, 0.012, 1), (0.05, 0.03, 0.02, 1), 0.85, 0.55, 5.0),
        "bronze": make_metal("DullBronze", (0.07, 0.045, 0.02, 1), (0.14, 0.09, 0.04, 1), 1.0, 0.45, 8.0),
        "panel": make_metal("Panel", (0.006, 0.006, 0.006, 1), (0.018, 0.014, 0.012, 1), 0.3, 0.8, 4.0),
        "slate": make_metal("Slate", (0.01, 0.012, 0.012, 1), (0.03, 0.033, 0.03, 1), 0.0, 0.75, 3.0),
    }


def add_edge(width, height, thickness, z, material, bevel):
    """A rim round the panel: four boxes along its sides, thickness wide."""
    for side in (-1, 1):
        add_box(width, thickness, thickness, (0, side * (height / 2 - thickness / 2), z), material, bevel)
        add_box(thickness, height, thickness, (side * (width / 2 - thickness / 2), 0, z), material, bevel)


def make_iron(materials):
    iron, bronze = materials["iron"], materials["bronze"]
    add_box(WIDTH, HEIGHT, 0.2, (0, 0, 0), iron, 0.03)
    add_edge(WIDTH - 0.5, HEIGHT - 0.5, 0.05, 0.11, bronze, 0.015)
    add_edge(WIDTH, HEIGHT, 0.14, 0.13, iron, 0.04)
    # Rivets along the rolled edge, as far apart on every side.
    spacing = 0.45
    for count, length, place in ((int(WIDTH / spacing), WIDTH, "x"), (int(HEIGHT / spacing), HEIGHT, "y")):
        for index in range(count):
            along = -length / 2 + (index + 0.5) * length / count
            for side in (-1, 1):
                if place == "x":
                    add_rivet(along, side * (HEIGHT / 2 - 0.07), 0.21, 0.035, iron)
                else:
                    add_rivet(side * (WIDTH / 2 - 0.07), along, 0.21, 0.035, iron)


def make_bronze(materials):
    iron, bronze, panel = materials["iron"], materials["bronze"], materials["panel"]
    add_box(WIDTH - 0.2, HEIGHT - 0.2, 0.1, (0, 0, 0), panel, 0.0)
    add_edge(WIDTH, HEIGHT, 0.22, 0.08, iron, 0.05)
    # A plate of bronze on each corner, an L of two boxes with a rivet where they meet.
    for x_side in (-1, 1):
        for y_side in (-1, 1):
            x, y = x_side * (WIDTH / 2 - 0.45), y_side * (HEIGHT / 2 - 0.45)
            add_box(0.9, 0.3, 0.06, (x, y_side * (HEIGHT / 2 - 0.15), 0.22), bronze, 0.02)
            add_box(0.3, 0.9, 0.06, (x_side * (WIDTH / 2 - 0.15), y, 0.22), bronze, 0.02)
            add_rivet(x_side * (WIDTH / 2 - 0.15), y_side * (HEIGHT / 2 - 0.15), 0.27, 0.05, iron)


def make_slate(materials):
    bronze, slate = materials["bronze"], materials["slate"]
    add_box(WIDTH - 0.1, HEIGHT - 0.1, 0.2, (0, 0, 0), slate, 0.06)
    add_edge(WIDTH, HEIGHT, 0.08, 0.1, bronze, 0.02)
    add_edge(WIDTH - 0.4, HEIGHT - 0.4, 0.03, 0.1, bronze, 0.01)


bpy.ops.wm.read_factory_settings(use_empty=True)
{"iron": make_iron, "bronze": make_bronze, "slate": make_slate}[LOOK](make_materials())
render(WIDTH, 900, 480, FRAME_OUTPUT)
