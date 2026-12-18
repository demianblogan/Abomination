# Renders the title of the main menu, ABOMINATION, as a picture on transparency, in one of three styles (the author chose
# bronze, the default; see MakeGameOverTitle.py for the title of the death screen, made the same way):
#   stone  - letters of Cormorant SC carved out of the weathered sandstone of the chapel, moss and lichen in their hollows,
#            chipped edges, lit from below by a torch;
#   bronze - letters of Cormorant SC cast in bronze gone green with verdigris, like a plaque on the door of a church, the
#            raised edges rubbed back to brown metal;
#   iron   - letters of Oswald as plates of rusty, dented iron with dried blood, like GAME OVER.
#
# Run from the repository root:
#   blender -b --python Tools/Blender/MakeMainTitle.py -- [<style> [<output.png>]]
# Writes the picture (2000 x 400, transparent) to the given path, by default Assets/UI/Images/MainTitle.png.
# Then run MakeMainTitleGlow.py, which makes the outline and the glow of the title from the picture.

import math
import os
import sys

import bpy

ROOT = os.getcwd()
ARGUMENTS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
STYLE = ARGUMENTS[0] if ARGUMENTS else "bronze"
OUTPUT = ARGUMENTS[1] if len(ARGUMENTS) > 1 else os.path.join(ROOT, "Assets", "UI", "Images", "MainTitle.png")
FONTS = {
    "stone": "CormorantSCBold.ttf",
    "bronze": "CormorantSCBold.ttf",
    "iron": "OswaldBold.ttf",
}


def node(nodes, kind, location, **inputs):
    created = nodes.new(kind)
    created.location = location
    for name, value in inputs.items():
        created.inputs[name].default_value = value
    return created


def mix_color(nodes, links, location, factor, first, second):
    """A mix of two colors (each a node output or an RGBA tuple) by a factor output."""
    mix = node(nodes, "ShaderNodeMix", location)
    mix.data_type = "RGBA"
    links.new(factor, mix.inputs[0])
    for index, color in ((6, first), (7, second)):
        if isinstance(color, tuple):
            mix.inputs[index].default_value = color
        else:
            links.new(color, mix.inputs[index])
    return mix.outputs[2]


def ramp(nodes, links, location, value, low, high):
    """A sharp step of a value between low and high: 0 below, 1 above."""
    step = node(nodes, "ShaderNodeValToRGB", location)
    step.color_ramp.elements[0].position = low
    step.color_ramp.elements[1].position = high
    links.new(value, step.inputs["Fac"])
    return step.outputs["Color"]


def make_stone():
    """Weathered sandstone of the chapel, grey-green with damp: soft blotches of two tones, darker in its hollows (where
    dirt and water gather), moss and lichen in patches, pitted and chipped."""
    material = bpy.data.materials.new("Stone")
    material.use_nodes = True
    nodes, links = material.node_tree.nodes, material.node_tree.links
    shader = nodes["Principled BSDF"]
    coordinates = node(nodes, "ShaderNodeTexCoord", (-1400, 0)).outputs["Object"]

    # Two tones of the stone in blotches of different sizes (no direction: stone has no grain like wood).
    tone = node(nodes, "ShaderNodeTexNoise", (-1100, 300), Scale=14.0, Detail=12.0, Roughness=0.7)
    links.new(coordinates, tone.inputs["Vector"])
    stone = mix_color(nodes, links, (-800, 300), tone.outputs["Fac"], (0.11, 0.115, 0.10, 1.0), (0.27, 0.27, 0.23, 1.0))

    # Dirt in the hollows: ambient occlusion, dark where the stroke meets the serif, inside the bowls of the letters.
    occlusion = node(nodes, "ShaderNodeAmbientOcclusion", (-800, 0))
    occlusion.inputs["Distance"].default_value = 0.03
    dirt = ramp(nodes, links, (-600, 0), occlusion.outputs["AO"], 0.55, 0.95)
    dirty = mix_color(nodes, links, (-450, 250), dirt, (0.035, 0.04, 0.03, 1.0), stone)

    # Moss and lichen: dull green patches.
    moss_noise = node(nodes, "ShaderNodeTexNoise", (-1100, -300), Scale=11.0, Detail=12.0, Roughness=0.75)
    links.new(coordinates, moss_noise.inputs["Vector"])
    moss = ramp(nodes, links, (-800, -300), moss_noise.outputs["Fac"], 0.58, 0.66)
    with_moss = mix_color(nodes, links, (-250, 150), moss, dirty, (0.06, 0.085, 0.04, 1.0))
    links.new(with_moss, shader.inputs["Base Color"])
    shader.inputs["Roughness"].default_value = 0.95

    # Pits and chips: coarse and fine noise as bumps.
    pits = node(nodes, "ShaderNodeTexNoise", (-800, -600), Scale=60.0, Detail=12.0, Roughness=0.75)
    links.new(coordinates, pits.inputs["Vector"])
    bump = node(nodes, "ShaderNodeBump", (-250, -500), Strength=0.8)
    links.new(pits.outputs["Fac"], bump.inputs["Height"])
    links.new(bump.outputs["Normal"], shader.inputs["Normal"])
    return material


def make_bronze():
    """Old bronze: blue-green verdigris over everything, dark in the hollows, brown metal showing on the sharp edges, where
    hands and weather rubbed the patina away."""
    material = bpy.data.materials.new("Bronze")
    material.use_nodes = True
    nodes, links = material.node_tree.nodes, material.node_tree.links
    shader = nodes["Principled BSDF"]
    coordinates = node(nodes, "ShaderNodeTexCoord", (-1400, 0)).outputs["Object"]

    patina_noise = node(nodes, "ShaderNodeTexNoise", (-1100, 450), Scale=12.0, Detail=12.0, Roughness=0.65)
    links.new(coordinates, patina_noise.inputs["Vector"])
    patina = mix_color(nodes, links, (-800, 450), patina_noise.outputs["Fac"], (0.05, 0.12, 0.09, 1.0),
                       (0.17, 0.28, 0.21, 1.0))

    # The edges: pointiness is high on convex edges (the rim of every stroke).
    geometry = node(nodes, "ShaderNodeNewGeometry", (-1100, 150))
    bare = ramp(nodes, links, (-800, 150), geometry.outputs["Pointiness"], 0.53, 0.6)
    occlusion = node(nodes, "ShaderNodeAmbientOcclusion", (-1100, -100))
    occlusion.inputs["Distance"].default_value = 0.03
    dirt = ramp(nodes, links, (-800, -100), occlusion.outputs["AO"], 0.55, 0.95)
    color = mix_color(nodes, links, (-500, 300), bare, patina, (0.30, 0.17, 0.07, 1.0))
    color = mix_color(nodes, links, (-300, 300), dirt, (0.02, 0.035, 0.025, 1.0), color)
    links.new(color, shader.inputs["Base Color"])

    metallic = node(nodes, "ShaderNodeMapRange", (-450, 0), **{"To Min": 0.0, "To Max": 0.95})
    links.new(bare, metallic.inputs["Value"])
    links.new(metallic.outputs["Result"], shader.inputs["Metallic"])
    roughness = node(nodes, "ShaderNodeMapRange", (-450, -200), **{"To Min": 0.9, "To Max": 0.35})
    links.new(bare, roughness.inputs["Value"])
    links.new(roughness.outputs["Result"], shader.inputs["Roughness"])

    pits = node(nodes, "ShaderNodeTexNoise", (-800, -500), Scale=70.0, Detail=10.0)
    links.new(coordinates, pits.inputs["Vector"])
    bump = node(nodes, "ShaderNodeBump", (-250, -500), Strength=0.35)
    links.new(pits.outputs["Fac"], bump.inputs["Height"])
    links.new(bump.outputs["Normal"], shader.inputs["Normal"])
    return material


def make_iron():
    """Dark iron with patches of rust, pitted, with dried blood running down (as GAME OVER)."""
    material = bpy.data.materials.new("RustyIron")
    material.use_nodes = True
    nodes, links = material.node_tree.nodes, material.node_tree.links
    shader = nodes["Principled BSDF"]
    coordinates = node(nodes, "ShaderNodeTexCoord", (-1400, 0)).outputs["Object"]

    rust_noise = node(nodes, "ShaderNodeTexNoise", (-1100, 200), Scale=6.0, Detail=12.0, Roughness=0.65)
    links.new(coordinates, rust_noise.inputs["Vector"])
    rust = ramp(nodes, links, (-800, 200), rust_noise.outputs["Fac"], 0.5, 0.62)
    rust_color = mix_color(nodes, links, (-800, 450), rust_noise.outputs["Fac"], (0.10, 0.035, 0.015, 1.0),
                           (0.24, 0.085, 0.03, 1.0))
    iron = mix_color(nodes, links, (-500, 300), rust, (0.07, 0.065, 0.06, 1.0), rust_color)

    stretch = node(nodes, "ShaderNodeMapping", (-1100, -250))
    stretch.inputs["Scale"].default_value = (14.0, 1.6, 14.0)
    links.new(coordinates, stretch.inputs["Vector"])
    blood_noise = node(nodes, "ShaderNodeTexNoise", (-850, -250), Scale=3.0, Detail=6.0)
    links.new(stretch.outputs["Vector"], blood_noise.inputs["Vector"])
    blood = ramp(nodes, links, (-600, -250), blood_noise.outputs["Fac"], 0.52, 0.58)
    color = mix_color(nodes, links, (-300, 150), blood, iron, (0.16, 0.012, 0.008, 1.0))
    links.new(color, shader.inputs["Base Color"])

    metallic = node(nodes, "ShaderNodeMapRange", (-300, -100), **{"To Min": 0.85, "To Max": 0.1})
    links.new(rust, metallic.inputs["Value"])
    links.new(metallic.outputs["Result"], shader.inputs["Metallic"])
    roughness = node(nodes, "ShaderNodeMapRange", (-300, -300), **{"To Min": 0.45, "To Max": 0.9})
    links.new(rust, roughness.inputs["Value"])
    links.new(roughness.outputs["Result"], shader.inputs["Roughness"])

    pits = node(nodes, "ShaderNodeTexNoise", (-800, -550), Scale=40.0, Detail=8.0)
    links.new(coordinates, pits.inputs["Vector"])
    bump = node(nodes, "ShaderNodeBump", (-300, -500), Strength=0.35)
    links.new(pits.outputs["Fac"], bump.inputs["Height"])
    links.new(bump.outputs["Normal"], shader.inputs["Normal"])
    return material


def make_title(material):
    """The letters as one clean solid. A font draws some letters of overlapping outlines (the serifs of Cormorant SC are
    outlines of their own over the stems), and the bevel of a text in Blender goes wrong where outlines overlap: long
    thin spikes. So the text is only extruded, made a mesh, and fused into one solid by remeshing it in small cubes
    (voxels), which also rounds its edges a little; smooth shading hides the cubes."""
    bpy.ops.object.text_add(location=(0, 0, 0))
    title = bpy.context.object
    title.data.body = "ABOMINATION"
    title.data.font = bpy.data.fonts.load(os.path.join(ROOT, "Assets", "Fonts", FONTS[STYLE]))
    title.data.align_x = "CENTER"
    title.data.align_y = "CENTER"
    title.data.space_character = 1.08
    title.data.extrude = 0.07
    title.data.resolution_u = 16
    bpy.ops.object.convert(target="MESH")

    remesh = title.modifiers.new("Remesh", "REMESH")
    remesh.mode = "VOXEL"
    remesh.voxel_size = 0.004
    remesh.adaptivity = 0.0
    smooth = title.modifiers.new("Smooth", "CORRECTIVE_SMOOTH")
    smooth.iterations = 4
    # The strokes of Cormorant SC are thin for a title seen across a screen: the solid grows a little along its normals
    # (the serif font only; Oswald is heavy already).
    is_thin = FONTS[STYLE].startswith("Cormorant")
    if is_thin:
        grow = title.modifiers.new("Grow", "DISPLACE")
        grow.strength = 0.006
    bpy.ops.object.modifier_apply(modifier=remesh.name)
    bpy.ops.object.modifier_apply(modifier=smooth.name)
    if is_thin:
        bpy.ops.object.modifier_apply(modifier=grow.name)
    bpy.ops.object.shade_smooth()

    title.data.materials.append(material)
    title.rotation_euler = (math.radians(90), 0, 0)
    return title


def light_and_render(title):
    scene = bpy.context.scene
    bpy.ops.object.camera_add(location=(0, -9.0, 0.0), rotation=(math.radians(90), 0, 0))
    camera = bpy.context.object
    camera.data.type = "ORTHO"
    # The title fills the width of the picture with a little margin.
    bpy.context.view_layer.update()
    width = title.dimensions.x
    camera.data.ortho_scale = width * 1.08
    scene.camera = camera

    # A warm torch below, as wide as the title so every letter gets as much of it, a cold fill from above right (the
    # foggy sky), a faint rim from behind.
    bpy.ops.object.light_add(type="AREA", location=(0.0, -3.0, -2.2))
    torch = bpy.context.object
    torch.data.shape = "RECTANGLE"
    torch.data.energy = 900
    torch.data.color = (1.0, 0.7, 0.45)
    torch.data.size = 8.0
    torch.data.size_y = 1.5
    torch.rotation_euler = (math.radians(60), 0, 0)
    bpy.ops.object.light_add(type="AREA", location=(3.0, -3.0, 2.5))
    fill = bpy.context.object
    fill.data.energy = 450
    fill.data.color = (0.75, 0.85, 0.8)
    fill.data.size = 4.0
    fill.rotation_euler = (math.radians(-50), math.radians(30), 0)
    bpy.ops.object.light_add(type="AREA", location=(0.0, 2.0, 0.5))
    rim = bpy.context.object
    rim.data.energy = 250
    rim.data.color = (0.9, 0.85, 0.7)
    rim.data.size = 8.0
    rim.rotation_euler = (math.radians(-90), 0, 0)

    world = bpy.data.worlds.new("World")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.0
    scene.world = world

    scene.render.engine = "CYCLES"
    scene.cycles.samples = 128
    scene.cycles.use_denoising = True
    scene.render.film_transparent = True
    scene.render.resolution_x = 2000
    scene.render.resolution_y = 400
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.view_settings.view_transform = "Standard"
    scene.render.filepath = OUTPUT
    bpy.ops.render.render(write_still=True)
    print("TITLE", OUTPUT)


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    materials = {"stone": make_stone, "bronze": make_bronze, "iron": make_iron}
    title = make_title(materials[STYLE]())
    light_and_render(title)


main()
