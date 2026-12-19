# Makes the pictures of the loading screen of an episode: the bar along the top and the bottom of the screen, and the
# empty groove the loading fills (the fill itself is drawn by Shaders/LoadingFill). Episode 1: blackened wrought iron,
# rows of rivets, a thin line of dull bronze; dark and dim, so the bars frame the picture without drawing the eye.
# Rendered with Cycles, seen straight from above with an orthographic camera, on transparency.
#
# Run from the repository root:
#   blender -b --python Tools/Blender/MakeLoadingBars.py -- [<bar.png> <groove.png>]
# Writes Assets/UI/Images/LoadingBarEpisode1.png (1920 x 150: the width of a 1080p screen, as high as the bar there, see
# LoadingScreen.rcss) and Assets/UI/Images/LoadingGroove.png (1000 x 100, shown at 700 x 70 dp) by default.

import math
import os
import sys

import bpy

ARGUMENTS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
IMAGES = os.path.join(ROOT, "Assets", "UI", "Images")
BAR_OUTPUT = ARGUMENTS[0] if len(ARGUMENTS) > 0 else os.path.join(IMAGES, "LoadingBarEpisode1.png")
GROOVE_OUTPUT = ARGUMENTS[1] if len(ARGUMENTS) > 1 else os.path.join(IMAGES, "LoadingGroove.png")

# The node helpers of the title of the main menu (node, mix_color), without running it.
TITLE_SCRIPT = os.path.join(ROOT, "Tools", "Blender", "MakeMainTitle.py")
exec(compile(open(TITLE_SCRIPT, encoding="utf-8").read().replace("\nmain()", "\n"), TITLE_SCRIPT, "exec"))

# The sizes in Blender units: 100 pixels of the pictures are 1 unit.
BAR_WIDTH, BAR_HEIGHT = 19.2, 1.5
GROOVE_WIDTH, GROOVE_HEIGHT = 9.0, 0.7
# The groove picture is a little wider than the groove, for its end caps: 9.6 units are its 1000 pixels.
GROOVE_PICTURE_WIDTH = 9.6


def make_metal(name, dark, light, metallic, roughness, scale):
    """A metal: noise mixes a dark and a lighter color (rust, wear), a fine noise roughens its surface."""
    material = bpy.data.materials.new(name)
    material.use_nodes = True
    nodes, links = material.node_tree.nodes, material.node_tree.links
    shader = nodes["Principled BSDF"]
    coordinates = node(nodes, "ShaderNodeTexCoord", (-1400, 0))
    stains = node(nodes, "ShaderNodeTexNoise", (-1100, 200), Scale=scale, Detail=12.0, Roughness=0.65)
    links.new(coordinates.outputs["Object"], stains.inputs["Vector"])
    links.new(mix_color(nodes, links, (-800, 200), stains.outputs["Fac"], dark, light), shader.inputs["Base Color"])
    grain = node(nodes, "ShaderNodeTexNoise", (-800, -500), Scale=60.0, Detail=8.0)
    links.new(coordinates.outputs["Object"], grain.inputs["Vector"])
    bump = node(nodes, "ShaderNodeBump", (-300, -400), Strength=0.4)
    links.new(grain.outputs["Fac"], bump.inputs["Height"])
    links.new(bump.outputs["Normal"], shader.inputs["Normal"])
    shader.inputs["Metallic"].default_value = metallic
    shader.inputs["Roughness"].default_value = roughness
    return material


def add_box(size_x, size_y, size_z, location, material, bevel=0.015):
    """A box with rounded edges (a bevel modifier), its size applied so the bevel is even."""
    bpy.ops.mesh.primitive_cube_add(size=1, location=location)
    box = bpy.context.object
    box.scale = (size_x, size_y, size_z)
    bpy.ops.object.transform_apply(scale=True)
    if bevel > 0:
        modifier = box.modifiers.new("Bevel", "BEVEL")
        modifier.width = bevel
        modifier.segments = 2
    box.data.materials.append(material)
    return box


def add_rivet(x, y, z, radius, material):
    """A rivet: a flattened sphere."""
    bpy.ops.mesh.primitive_uv_sphere_add(radius=radius, location=(x, y, z))
    rivet = bpy.context.object
    rivet.scale.z = 0.55
    rivet.data.materials.append(material)
    bpy.ops.object.shade_smooth()


def make_bar():
    """The bar: a plate of black iron, a thick rolled edge along each side with a row of rivets on it, and a thin
    strip of dull bronze inside each edge. The top of the picture is the outer edge of the screen (the bottom bar
    is the same picture flipped)."""
    iron = make_metal("BlackIron", (0.012, 0.012, 0.012, 1), (0.05, 0.03, 0.02, 1), 0.85, 0.55, 5.0)
    bronze = make_metal("DullBronze", (0.07, 0.045, 0.02, 1), (0.14, 0.09, 0.04, 1), 1.0, 0.45, 8.0)
    # Wider than the picture, so the ends of the plate and of the edges are out of it.
    add_box(BAR_WIDTH + 0.4, BAR_HEIGHT, 0.2, (0, 0, 0), iron, 0.02)
    for side in (-1, 1):
        add_box(BAR_WIDTH + 0.4, 0.05, 0.05, (0, side * (BAR_HEIGHT / 2 - 0.2), 0.11), bronze)
        add_box(BAR_WIDTH + 0.4, 0.1, 0.1, (0, side * (BAR_HEIGHT / 2 - 0.06), 0.12), iron, 0.03)
    rivet_count = 32
    for index in range(rivet_count):
        x = -BAR_WIDTH / 2 + (index + 0.5) * BAR_WIDTH / rivet_count
        for side in (-1, 1):
            add_rivet(x, side * (BAR_HEIGHT / 2 - 0.06), 0.18, 0.035, iron)


def make_groove():
    """The groove: an iron frame with a long slot cut through it (a boolean), an almost black floor under the slot,
    and an end cap with a bronze rivet at each end."""
    iron = make_metal("BlackIron", (0.012, 0.012, 0.012, 1), (0.05, 0.03, 0.02, 1), 0.85, 0.55, 5.0)
    bronze = make_metal("DullBronze", (0.07, 0.045, 0.02, 1), (0.14, 0.09, 0.04, 1), 1.0, 0.45, 8.0)
    floor = make_metal("Floor", (0.004, 0.004, 0.004, 1), (0.01, 0.008, 0.007, 1), 0.0, 0.9, 5.0)
    frame = add_box(GROOVE_WIDTH, GROOVE_HEIGHT, 0.16, (0, 0, 0), iron, 0.0)
    # The slot: 0.15 units of frame at each end, 0.14 above and below. The fill is drawn exactly into it, so
    # LoadingScreen.rcss places #fill at the same share of the picture.
    slot = add_box(GROOVE_WIDTH - 0.3, GROOVE_HEIGHT - 0.28, 0.4, (0, 0, 0.12), iron, 0.0)
    cut = frame.modifiers.new("Cut", "BOOLEAN")
    cut.object = slot
    cut.operation = "DIFFERENCE"
    bpy.context.view_layer.objects.active = frame
    bpy.ops.object.modifier_apply(modifier="Cut")
    bpy.data.objects.remove(slot)
    bevel = frame.modifiers.new("Bevel", "BEVEL")
    bevel.width = 0.02
    bevel.segments = 2
    add_box(GROOVE_WIDTH - 0.3, GROOVE_HEIGHT - 0.28, 0.02, (0, 0, -0.04), floor, 0.0)
    for side in (-1, 1):
        add_box(0.22, GROOVE_HEIGHT + 0.14, 0.24, (side * (GROOVE_WIDTH / 2 + 0.05), 0, 0.02), iron, 0.03)
        add_rivet(side * (GROOVE_WIDTH / 2 + 0.05), 0, 0.16, 0.045, bronze)


def render(width_in_units, width_in_pixels, height_in_pixels, output):
    """Renders the scene from straight above: an orthographic camera as wide as the picture, a dim warm light from
    the upper left and a dimmer cold one from the lower right, so the iron stays dark and only edges catch light."""
    scene = bpy.context.scene
    bpy.ops.object.camera_add(location=(0, 0, 10))
    camera = bpy.context.object
    camera.data.type = "ORTHO"
    camera.data.ortho_scale = width_in_units
    scene.camera = camera

    bpy.ops.object.light_add(type="AREA", location=(-4, 3, 4))
    key = bpy.context.object
    key.data.energy = 250
    key.data.size = 10
    key.data.color = (1.0, 0.85, 0.7)
    key.rotation_euler = (math.radians(-30), math.radians(-35), 0)
    bpy.ops.object.light_add(type="AREA", location=(3, -2, 5))
    fill = bpy.context.object
    fill.data.energy = 90
    fill.data.size = 12
    fill.data.color = (0.75, 0.85, 0.8)
    fill.rotation_euler = (math.radians(20), math.radians(30), 0)

    scene.render.engine = "CYCLES"
    scene.cycles.samples = 32
    scene.cycles.use_denoising = True
    scene.render.film_transparent = True
    scene.render.resolution_x = width_in_pixels
    scene.render.resolution_y = height_in_pixels
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.view_settings.view_transform = "Standard"
    scene.render.filepath = output
    bpy.ops.render.render(write_still=True)
    print("Written", output)


bpy.ops.wm.read_factory_settings(use_empty=True)
make_bar()
render(BAR_WIDTH, 1920, 150, BAR_OUTPUT)

bpy.ops.wm.read_factory_settings(use_empty=True)
make_groove()
render(GROOVE_PICTURE_WIDTH, 1000, 100, GROOVE_OUTPUT)
