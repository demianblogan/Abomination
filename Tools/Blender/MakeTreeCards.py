# Makes the pictures of the flat trees of the forest on the ridges round the town (see Tools/LevelBuilder/Forest.cs): a
# tree of MakeTrees.py seen from the side, cut out of a transparent background, like the grass and the arched doors (the
# level shader throws transparent texels away, Lit.frag). A flat tree is two such pictures crossed, standing upright:
# far away and in the fog it cannot be told from a model, and it costs two quads instead of a thousand triangles.
#   - Tree_DeadGnarled: the big gnarled tree of the courtyard (DeadTree);
#   - Tree_DeadSlender: the slender one (DeadTreeSlender);
#   - Tree_DeadTall: another gnarled one, grown from another seed (its limbs on other sides).
#
# Each picture is 256 x 256 texels over 8 x 8 m (32 texels to the meter, as the walls), the foot of the trunk in the
# middle of its bottom edge. The tree is rendered four times as fine (1024 x 1024, orthographic, from the front, lit by
# an even grey sky and a weak sun from above), then every 4 x 4 block becomes one texel: opaque if a quarter of the block
# is wood (so the thin twigs, narrower than a texel, still show, a little thicker), its color the average of the wood in
# it; transparent texels get the average color of the whole tree (the smaller mipmap levels blend them in at the edges).
#
# Run from the repository root:
#   blender -b --python Tools/Blender/MakeTreeCards.py -- [--install]
# Writes the pictures to Build/TreeCards, to be looked at first, or with --install to Assets/Textures/Episode1; and a
# preview of the three, enlarged, on the grey-green of the fog, Build/TreeCards/Preview.png.

import os
import sys

import bpy
import numpy as np

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import MakeTrees  # noqa: E402  (the trees themselves)

ROOT = os.getcwd()
ARGUMENTS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUTPUT = (os.path.join(ROOT, "Assets", "Textures", "Episode1") if "--install" in ARGUMENTS
          else os.path.join(ROOT, "Build", "TreeCards"))
PREVIEW = os.path.join(ROOT, "Build", "TreeCards", "Preview.png")

SIZE, FINE, METERS = 256, 4, 8.0


def setup_scene():
    """An orthographic camera looking north (+y) at a square of METERS from the ground up, an even grey sky, a weak sun."""
    scene = bpy.context.scene
    bpy.ops.object.camera_add(location=(0.0, -30.0, METERS / 2))
    camera = bpy.context.object
    camera.rotation_euler = (np.radians(90), 0.0, 0.0)
    camera.data.type = "ORTHO"
    camera.data.ortho_scale = METERS
    scene.camera = camera
    bpy.ops.object.light_add(type="SUN", location=(0, 0, 10))
    sun = bpy.context.object
    sun.data.energy = 1.5
    sun.rotation_euler = (np.radians(35), 0.0, np.radians(-20))
    world = bpy.data.worlds.new("Sky")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (1.0, 1.0, 1.0, 1.0)
    world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.7
    scene.world = world
    scene.render.engine = "BLENDER_EEVEE"
    scene.render.film_transparent = True
    scene.render.resolution_x = scene.render.resolution_y = SIZE * FINE
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    # The colors as the textures hold them: no film curve.
    scene.view_settings.view_transform = "Standard"
    return scene


def render(scene, tree, name):
    """Renders the tree alone, its foot on the ground in the middle, and returns the fine picture (rows from the bottom,
    RGBA floats)."""
    for other in bpy.data.objects:
        if other.type == "MESH":
            other.hide_render = other is not tree
    # The foot of the trunk: the middle of the wood in its lowest half meter (the roots spread round it).
    lowest = min(vertex.co.z for vertex in tree.data.vertices)
    foot = [vertex.co.x for vertex in tree.data.vertices if vertex.co.z < lowest + 0.5]
    tree.location = (-sum(foot) / len(foot), 0.0, -lowest)
    path = os.path.join(ROOT, "Build", "TreeCards", name + "_Fine.png")
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    image = bpy.data.images.load(path)
    pixels = np.array(image.pixels[:], dtype=np.float32).reshape(SIZE * FINE, SIZE * FINE, 4)
    bpy.data.images.remove(image)
    return pixels


def to_card(fine):
    """Every FINE x FINE block one texel: opaque where a quarter of the block is wood."""
    blocks = fine.reshape(SIZE, FINE, SIZE, FINE, 4)
    alpha = blocks[..., 3]
    coverage = alpha.mean(axis=(1, 3))
    weight = alpha.sum(axis=(1, 3))
    color = (blocks[..., :3] * alpha[..., None]).sum(axis=(1, 3)) / np.maximum(weight, 1e-6)[..., None]
    opaque = coverage >= 0.25
    average = color[opaque].mean(axis=0)
    card = np.zeros((SIZE, SIZE, 4), dtype=np.float32)
    card[..., :3] = np.where(opaque[..., None], color, average)
    card[..., 3] = opaque.astype(np.float32)
    return card


def save(pixels, path):
    height, width = pixels.shape[:2]
    image = bpy.data.images.new(os.path.basename(path), width, height, alpha=True)
    image.pixels[:] = pixels.ravel()
    image.filepath_raw = path
    image.file_format = "PNG"
    image.save()
    bpy.data.images.remove(image)
    print(f"WROTE {path}")


def preview(cards):
    """The three side by side, each texel 2 x 2, on the grey-green of the fog."""
    fog = np.array([0.36, 0.40, 0.35], dtype=np.float32)
    row = []
    for card in cards:
        big = card.repeat(2, axis=0).repeat(2, axis=1)
        rgb = big[..., :3] * big[..., 3:] + fog * (1 - big[..., 3:])
        row.append(np.concatenate([rgb, np.ones(rgb.shape[:2] + (1,), dtype=np.float32)], axis=2))
    save(np.concatenate(row, axis=1), PREVIEW)


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    os.makedirs(OUTPUT, exist_ok=True)
    os.makedirs(os.path.dirname(PREVIEW), exist_ok=True)
    material = MakeTrees.make_material()
    trees = [(MakeTrees.make_tree(material), "Tree_DeadGnarled"),
             (MakeTrees.make_slender_tree(material), "Tree_DeadSlender"),
             (MakeTrees.make_tree(material, 15, "DeadTreeTall"), "Tree_DeadTall")]
    scene = setup_scene()
    cards = []
    for tree, name in trees:
        card = to_card(render(scene, tree, name))
        save(card, os.path.join(OUTPUT, name + ".png"))
        cards.append(card)
    preview(cards)


main()
