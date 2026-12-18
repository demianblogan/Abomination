# Makes the body in a sack of Episode 1: a dead man sewn into burlap, lying on his back, tied with rope at the ankles, the
# waist (over his crossed hands) and the neck, the end of the sack gathered over his head and tied, its burlap fanned out
# above the knot. The shape tells a man: the feet sticking up, the narrow legs, the hips, the wide shoulders, the neck
# pinched by the rope, the round head. Old blood has soaked through at the head and the chest and seeped out along the
# side he lies on.
#
# Low-poly like the props of Quake (see MakeStreetProps.py): one tube of rings along the body, each ring an ellipse flat
# underneath (the body lies on the ground), and three rings of rope. One texture of 64 x 64 texels made here: the burlap
# unrolled round the body (u round it, v along it, the head at the top) with the blood painted where it soaked through,
# and a strip of rope at the bottom; with a normal map (from a height made with the color) and roughness.
#
# The front of a model is glTF +Z, which Blender exports from its -Y. The body lies along Blender X, the head at +X. The
# model is moved to have the middle of its box at its origin (the game places a model so, see Renderer::ModelStore), and
# the script prints half its box in map units, for Tools/LevelBuilder/Props.cs.
#
# Run from the repository root:
#   blender -b --python Tools/Blender/MakeBodySack.py -- [--install]
# Writes BodySack.glb to Build/BodySack, to be looked at first, or with --install to Assets/Models/Props; and a preview,
# Build/BodySackPreview.png.

import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

ROOT = os.getcwd()
ARGUMENTS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUTPUT = (os.path.join(ROOT, "Assets", "Models", "Props") if "--install" in ARGUMENTS
          else os.path.join(ROOT, "Build", "BodySack"))
PREVIEW = os.path.join(ROOT, "Build", "BodySackPreview.png")

SIZE = 64
ROPE_ROWS = 8  # the strip of rope at the bottom of the texture; the burlap is above it
SEGMENTS = 12  # corners of every ring

BURLAP = np.array((0.42, 0.37, 0.27))
ROPE = np.array((0.36, 0.30, 0.20))
BLOOD = np.array((0.15, 0.045, 0.03))  # old blood, nearly brown
BLOOD_FRESH = np.array((0.22, 0.04, 0.03))

rng = np.random.default_rng(57)

# The body from the feet (x 0) to the top of the sack (meters): where every ring is, how wide and how high it is, and how
# far its top is raised (the feet stick up). The rope rings are at the ankles, the waist and the neck.
RINGS = [
    # x,    width, height, lift
    (0.00, 0.10, 0.10, 0.04),
    (0.05, 0.22, 0.20, 0.06),  # the feet, toes up
    (0.13, 0.18, 0.12, 0.00),  # the ankles (rope)
    (0.30, 0.22, 0.14, 0.00),  # the shins
    (0.50, 0.25, 0.16, 0.00),  # the knees
    (0.72, 0.32, 0.18, 0.00),  # the thighs
    (0.92, 0.40, 0.21, 0.00),  # the hips
    (1.03, 0.36, 0.22, 0.00),  # the waist and the hands on it (rope)
    (1.20, 0.44, 0.23, 0.00),  # the chest
    (1.38, 0.52, 0.21, 0.00),  # the shoulders
    (1.48, 0.36, 0.17, 0.00),
    (1.55, 0.16, 0.13, 0.00),  # the neck (rope)
    (1.63, 0.22, 0.20, 0.00),  # the head
    (1.73, 0.24, 0.22, 0.00),
    (1.82, 0.18, 0.17, 0.00),
    (1.87, 0.09, 0.08, 0.00),  # the sack gathered over the head
    (1.90, 0.07, 0.06, 0.00),  # tied with rope
    (1.95, 0.15, 0.11, 0.00),  # the burlap above the knot, fanned out
    (1.99, 0.12, 0.09, 0.00),
]
LENGTH = RINGS[-1][0]
ROPE_AT = (0.13, 1.03, 1.55, 1.90)


# --- The texture -------------------------------------------------------------------------------------------------------

def blotch(u, v, center_u, center_v, radius_u, radius_v, seed):
    """How much of a blotch of blood covers each texel: 1 in its middle, ragged at its edge (u wraps round the body)."""
    du = np.minimum(np.abs(u - center_u), 1.0 - np.abs(u - center_u)) / radius_u
    dv = (v - center_v) / radius_v
    noise = np.random.default_rng(seed).normal(0.0, 0.25, u.shape)
    return np.clip(1.4 - np.sqrt(du * du + dv * dv) + noise, 0.0, 1.0)


def make_texture():
    """Color, normal and metal-roughness images, as float RGBA arrays with the top row first."""
    rows, columns = np.mgrid[0:SIZE, 0:SIZE]
    burlap_rows = SIZE - ROPE_ROWS
    # u round the body (0 and 1: underneath, 0.5: on top), v along it (0: feet, 1: head): v is 1 at the top row.
    u = (columns + 0.5) / SIZE
    v = 1.0 - (rows + 0.5) / burlap_rows

    # The weave: a checker of one texel, a few darker threads across, the fine noise.
    weave = np.where((rows + columns) % 2 == 0, 0.8, -0.8) + rng.normal(0.0, 0.6, (SIZE, SIZE))
    weave += np.where(rows % 9 == 4, -1.5, 0.0)
    weave /= np.abs(weave).max()
    color = BURLAP * (1.0 + 0.2 * weave)[..., None]
    # Dirt underneath, where it lies on the ground (u near 0 or 1): darker.
    underneath = np.clip((np.abs(u - 0.5) - 0.3) / 0.2, 0.0, 1.0)
    color *= (1.0 - 0.35 * underneath)[..., None]

    # The blood: soaked through at the face and the back of the head, at the chest, and a long seep along the left side
    # towards the ground; dark at the middle of every blotch, older and browner at its edge.
    blood = np.zeros((SIZE, SIZE))
    for center_u, center_v, radius_u, radius_v, seed in ((0.5, 0.86, 0.12, 0.06, 1), (0.08, 0.88, 0.1, 0.07, 2),
                                                         (0.55, 0.62, 0.09, 0.05, 3), (0.25, 0.7, 0.06, 0.18, 4),
                                                         (0.42, 0.42, 0.04, 0.03, 5)):
        blood = np.maximum(blood, blotch(u, v, center_u, center_v, radius_u, radius_v, seed))
    blood = np.where(rows < burlap_rows, blood, 0.0)
    stain = np.clip(blood * 1.6, 0.0, 1.0)
    blood_color = BLOOD + (BLOOD_FRESH - BLOOD) * np.clip(blood * 2.0 - 1.0, 0.0, 1.0)[..., None]
    color = color * (1.0 - stain[..., None]) + blood_color * (1.0 + 0.15 * weave)[..., None] * stain[..., None]

    # The rope at the bottom: twisted strands across the strip.
    rope = rows >= burlap_rows
    strands = np.where((columns + rows * 2) % 4 < 2, 0.25, -0.25) + rng.normal(0.0, 0.1, (SIZE, SIZE))
    color[rope] = (ROPE * (1.0 + strands[..., None]))[rope]

    image = np.ones((SIZE, SIZE, 4), np.float32)
    image[..., :3] = np.clip(color, 0.0, 1.0)

    # The relief from the weave and the strands; blood stiffens the burlap (flatter, smoother).
    height = np.where(rope, strands * 2.0, weave * (1.0 - 0.6 * stain)) * 0.2
    slope_x = (np.roll(height, -1, axis=1) - np.roll(height, 1, axis=1)) * 0.5
    slope_y = -(np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)) * 0.5
    n = np.stack([-slope_x, -slope_y, np.ones_like(height)], axis=-1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    normal = np.ones_like(image)
    normal[..., :3] = n * 0.5 + 0.5
    metal_roughness = np.ones_like(image)
    metal_roughness[..., 0] = 1.0
    metal_roughness[..., 1] = np.clip(0.95 - 0.35 * stain, 0.0, 1.0)  # glTF: green roughness, blue metalness
    metal_roughness[..., 2] = 0.0
    return image, normal, metal_roughness


def make_image(name, pixels, is_data):
    # The color space first: changing it later makes Blender generate the image again, black.
    image = bpy.data.images.new(name, SIZE, SIZE, alpha=False, is_data=is_data)
    # Blender stores pixels from the bottom row up.
    image.pixels.foreach_set(np.ascontiguousarray(np.flipud(pixels), dtype=np.float32).ravel())
    image.update()
    image.pack()
    return image


def make_material():
    color, normal, metal_roughness = make_texture()
    material = bpy.data.materials.new("BodySack")
    material.use_nodes = True
    nodes = material.node_tree.nodes
    links = material.node_tree.links
    shader = nodes["Principled BSDF"]

    def texture(image):
        node = nodes.new("ShaderNodeTexImage")
        node.image = image
        node.interpolation = "Closest"
        return node

    links.new(texture(make_image("BodySack", color, False)).outputs["Color"], shader.inputs["Base Color"])
    separate = nodes.new("ShaderNodeSeparateColor")
    links.new(texture(make_image("BodySack_MetalRough", metal_roughness, True)).outputs["Color"],
              separate.inputs["Color"])
    links.new(separate.outputs["Green"], shader.inputs["Roughness"])
    links.new(separate.outputs["Blue"], shader.inputs["Metallic"])
    normal_map = nodes.new("ShaderNodeNormalMap")
    links.new(texture(make_image("BodySack_Normal", normal, True)).outputs["Color"], normal_map.inputs["Color"])
    links.new(normal_map.outputs["Normal"], shader.inputs["Normal"])
    return material


# --- The geometry ------------------------------------------------------------------------------------------------------

def ring_points(x, width, height, lift, jitter):
    """The corners of a ring at x: an ellipse width x height standing on the ground (z 0), flattened underneath where it
    lies; corner 0 underneath, then round through one side, the top (corner SEGMENTS / 2) and the other side. jitter
    makes the burlap lumpy."""
    points = []
    for corner in range(SEGMENTS):
        angle = 2.0 * math.pi * corner / SEGMENTS - math.pi / 2.0  # -90 degrees: underneath
        y = math.cos(angle) * width / 2.0
        z = max(math.sin(angle), -0.75) * height / 2.0
        noise = rng.normal(0.0, jitter, 3)
        # Raised so the flat bottom lies on z 0; the top lifted by lift (the toes).
        points.append(Vector((x + noise[0], y + noise[1],
                              z + 0.75 * height / 2.0 + lift * max(math.sin(angle), 0.0) + noise[2])))
    return points


def v_of(x):
    """Where x along the body lies in the burlap of the texture (v: 0 at the feet, 1 at the head)."""
    burlap_bottom = ROPE_ROWS / SIZE
    return burlap_bottom + (1.0 - burlap_bottom) * x / LENGTH


def make_body(material):
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    rings = []
    for index, (x, width, height, lift) in enumerate(RINGS):
        jitter = 0.0 if index in (0, len(RINGS) - 1) else 0.008
        rings.append([bm.verts.new(point) for point in ring_points(x, width, height, lift, jitter)])

    # The sides: a quad between every two rings and two corners; u round the body (0 underneath, 0.5 on top).
    for ring in range(len(rings) - 1):
        for corner in range(SEGMENTS):
            following = (corner + 1) % SEGMENTS
            face = bm.faces.new((rings[ring][corner], rings[ring][following], rings[ring + 1][following],
                                 rings[ring + 1][corner]))
            for loop, (c, r) in zip(face.loops, ((corner, ring), (corner + 1, ring), (corner + 1, ring + 1),
                                                 (corner, ring + 1))):
                loop[uv].uv = (c / SEGMENTS, v_of(RINGS[r][0]))
    # The two ends closed (the bottom of the feet, the tied end of the sack).
    for ring, v in ((rings[0], v_of(0.0)), (rings[-1], v_of(LENGTH))):
        face = bm.faces.new(ring if ring is rings[-1] else list(reversed(ring)))
        for loop in face.loops:
            loop[uv].uv = (0.5, v)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])

    # The rope: a thin ring a little wider than the body where it is tied.
    for x in ROPE_AT:
        # As wide and high as the body is anywhere under the rope (it is 4 cm wide), and the lumps of the burlap: the
        # rope lies on the sack and never sinks into it.
        under = np.linspace(x - 0.03, x + 0.03, 7)
        width = max(np.interp(under, [r[0] for r in RINGS], [r[1] for r in RINGS])) + 0.02
        height = max(np.interp(under, [r[0] for r in RINGS], [r[2] for r in RINGS])) + 0.02
        inner = [bm.verts.new(p) for p in ring_points(x - 0.02, width, height, 0.0, 0.0)]
        outer = [bm.verts.new(p) for p in ring_points(x + 0.02, width, height, 0.0, 0.0)]
        for corner in range(SEGMENTS):
            following = (corner + 1) % SEGMENTS
            face = bm.faces.new((inner[corner], inner[following], outer[following], outer[corner]))
            for loop, (c, side) in zip(face.loops, ((corner, 0), (corner + 1, 0), (corner + 1, 1), (corner, 1))):
                loop[uv].uv = (c / SEGMENTS, (0.5 + side * 6.0) / SIZE)
            face.normal_update()
            # Facing out of the body.
            middle = face.calc_center_median()
            if face.normal.dot(Vector((0.0, middle.y, middle.z - height / 2.0))) < 0.0:
                face.normal_flip()

    mesh = bpy.data.meshes.new("BodySack")
    bm.to_mesh(mesh)
    bm.free()
    mesh.materials.append(material)
    obj = bpy.data.objects.new("BodySack", mesh)
    bpy.context.collection.objects.link(obj)

    # The middle of the box at the origin.
    corners = [vertex.co for vertex in obj.data.vertices]
    low = Vector([min(corner[axis] for corner in corners) for axis in range(3)])
    high = Vector([max(corner[axis] for corner in corners) for axis in range(3)])
    obj.data.transform(Matrix.Translation(-(low + high) / 2.0))
    half = (high - low) / 2.0 * 32.0
    triangles = sum(len(polygon.vertices) - 2 for polygon in obj.data.polygons)
    print(f"PROP BodySack: half box {half.x:.1f} x {half.y:.1f} x {half.z:.1f} units (Blender X, Y, Z), "
          f"{triangles} triangles")
    return obj


def export(obj):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUTPUT, obj.name + ".glb"), use_selection=True, export_format="GLB",
                              export_yup=True, export_apply=True, export_animations=False)


def render_preview(obj):
    """The body from two sides: from above at its side, and from its feet."""
    scene = bpy.context.scene
    bpy.ops.object.camera_add(location=(0.4, -2.6, 1.6))
    camera = bpy.context.object
    camera.rotation_euler = (math.radians(60), 0.0, math.radians(8))
    camera.data.lens = 35
    scene.camera = camera
    bpy.ops.object.light_add(type="SUN", location=(1, -1, 2))
    bpy.context.object.data.energy = 3.0
    bpy.context.object.rotation_euler = (math.radians(40), math.radians(15), math.radians(-30))
    world = bpy.data.worlds.new("World")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.08, 0.09, 0.085, 1.0)
    scene.world = world
    bpy.ops.mesh.primitive_plane_add(size=6.0, location=(0.0, 0.0, 0.0))
    ground = bpy.context.object
    ground_material = bpy.data.materials.new("Ground")
    ground_material.use_nodes = True
    ground_material.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.12, 0.11, 0.09, 1.0)
    ground.data.materials.append(ground_material)
    half_height = max(vertex.co.z for vertex in obj.data.vertices)
    obj.location = (0.0, 0.3, half_height)
    copy = obj.copy()
    bpy.context.collection.objects.link(copy)
    copy.location = (0.1, -0.5, half_height)
    copy.rotation_euler = (0.0, 0.0, math.radians(180))
    scene.render.engine = "BLENDER_EEVEE"
    scene.render.resolution_x = 1200
    scene.render.resolution_y = 800
    scene.render.filepath = PREVIEW
    bpy.ops.render.render(write_still=True)


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    os.makedirs(OUTPUT, exist_ok=True)
    body = make_body(make_material())
    export(body)
    render_preview(body)


main()
