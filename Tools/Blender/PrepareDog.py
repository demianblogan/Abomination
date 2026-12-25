# Prepares the dog for the game: the skinned dog with its skeleton and animations (see ASSETS.md for where it comes from),
# exported to Assets/Models/Enemies/Dog.glb.
# Run with Blender 5.2 (any folder):
#   blender -b --factory-startup --python Tools/Blender/PrepareDog.py -- <zombie_dog_animation.glb>
#
# What it does:
#   1. Turns the dog to look the way the game takes as the front, makes it LENGTH long and stands it on the ground.
#   2. Makes the clips of the game out of those of the model (CLIPS below): the pieces it needs, at the times it needs.
#   3. Scales the texture down to the coarseness of the rest of the game and gives it a little grain.

import math
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix, Quaternion, Vector

SOURCE = sys.argv[sys.argv.index("--") + 1]
TARGET = os.path.join(os.path.dirname(__file__), "..", "..", "Assets", "Models", "Enemies", "Dog.glb")
TEXTURE_SIZE = 256

# From the nose to the tail, standing (meters); the game draws it Gameplay::DogScale times bigger.
LENGTH = 1.1

# The clips of the model were made at 24 frames per second, those of the game are written at 30.
SOURCE_RATE = 24.0
RATE = 30

# The clips of the game. Each is a list of keys (time in seconds, clip of the model, its frame): between two keys of one
# clip the frames run evenly. The leap is put together of two clips, whose crouches are the same pose, and timed by
# Gameplay::DogSettings: it crouches for leapTakeoffTime (0.25 s), flies for 0.44 s, lands and recovers for 0.35 s.
CLIPS = {
    "Sniff": [(0.0, "idle", 0.0), (71.2 / 24, "idle", 71.2)],
    "Walk": [(0.0, "walk", 0.0), (26.4 / 24, "walk", 26.4)],
    "Run": [(0.0, "run", 0.0), (15.2 / 24, "run", 15.2)],
    "Leap": [(0.0, "attack 3", 0.0), (0.15, "attack 3", 7.0), (0.151, "Jump Edit", 0.0), (0.25, "Jump Edit", 4.0),
             (0.69, "Jump Edit", 18.4), (1.05, "Jump Edit", 32.0)],
    "Pain": [(0.0, "hit 2", 0.0), (15.2 / 24, "hit 2", 15.2)],
}

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=SOURCE)
scene = bpy.context.scene

armature = [obj for obj in bpy.data.objects if obj.type == 'ARMATURE'][0]
dog = [obj for obj in bpy.data.objects if obj.type == 'MESH' and obj.find_armature() == armature][0]

# Only the skeleton and the skin stay: the empty nodes above them and the sphere the importer draws bones with go.
world = armature.matrix_world.copy()
armature.parent = None
armature.matrix_world = world
if dog.parent != armature:
    world = dog.matrix_world.copy()
    dog.parent = armature
    dog.matrix_world = world
for obj in list(bpy.data.objects):
    if obj not in (armature, dog):
        bpy.data.objects.remove(obj, do_unlink=True)
armature.name = "DogSkeleton"
dog.name = "Dog"

file_pose = {bone.name: bone.matrix_basis.copy() for bone in armature.pose.bones}


def pose(clip, frame):
    """The skeleton in the pose of the clip at the frame (of the model or of the game)."""
    # Not every clip has keys for every bone: those without keep the pose of the file, not what move_root left.
    for bone, matrix in file_pose.items():
        armature.pose.bones[bone].matrix_basis = matrix
    action = bpy.data.actions[clip]
    armature.animation_data.action = action
    armature.animation_data.action_slot = action.slots[0]
    scene.frame_set(int(frame), subframe=frame - int(frame))
    bpy.context.view_layer.update()


def skin_points():
    """The points of the skin in the pose now (world)."""
    evaluated = dog.evaluated_get(bpy.context.evaluated_depsgraph_get())
    mesh = evaluated.to_mesh()
    points = np.empty(len(mesh.vertices) * 3, dtype=np.float32)
    mesh.vertices.foreach_get("co", points)
    evaluated.to_mesh_clear()
    matrix = np.array(evaluated.matrix_world)
    return points.reshape(-1, 3) @ matrix[:3, :3].T + matrix[:3, 3]


def head_of(bone):
    return armature.matrix_world @ armature.pose.bones[bone].head


# ---------- 1. its place ----------
# The exporter turns +Y of Blender into -Z, the front of everything in the game (Core::LocalForward).
pose("walk", 0.0)
along = head_of("Bip01 Neck_015") - head_of("Bip01 Tail_028")
armature.matrix_world = Matrix.Rotation(math.pi / 2 - math.atan2(along.y, along.x), 4, 'Z') @ armature.matrix_world
bpy.context.view_layer.update()
points = skin_points()
low, high = points.min(axis=0), points.max(axis=0)
middle = Vector(((low[0] + high[0]) / 2, (low[1] + high[1]) / 2, low[2]))
armature.matrix_world = (Matrix.Scale(LENGTH / float(high[1] - low[1]), 4) @ Matrix.Translation(-middle)
                         @ armature.matrix_world)
bpy.context.view_layer.update()
points = skin_points()
print("Size", points.max(axis=0) - points.min(axis=0), "triangles", len(dog.data.polygons))

# ---------- 2. the clips ----------
root = armature.pose.bones[0]
assert [bone for bone in armature.pose.bones if bone.parent is None] == [root], "more than one root"
channels = [(bone, path) for bone in armature.pose.bones
            for path in ("location", "rotation_quaternion", "scale")]
for bone in armature.pose.bones:
    bone.rotation_mode = 'QUATERNION'


def frame_at(keys, time):
    """The clip of the model and its frame for a time of a clip of the game."""
    for (start, clip, first), (end, next_clip, last) in zip(keys, keys[1:]):
        if time <= end and clip == next_clip:
            return clip, first + (last - first) * (time - start) / (end - start)
    return keys[-1][1], keys[-1][2]


def move_root(matrix):
    """Moves the whole skeleton by a matrix of the world, on top of its pose."""
    to_world = armature.matrix_world
    root.matrix = to_world.inverted() @ matrix @ to_world @ root.matrix
    bpy.context.view_layer.update()


clips = {}


def sample_clip(name, duration, set_pose):
    """The poses of a new clip: set_pose(time) sets the skeleton at every frame of it."""
    clips[name] = []
    for frame in range(round(duration * RATE) + 1):
        set_pose(min(frame / RATE, duration))
        clips[name].append([getattr(bone, path)[:] for bone, path in channels])


def write_clip(name, scale, root_change):
    """The clip of the poses sampled, its moves scale times as long, those of the root changed by a matrix."""
    for sample in clips[name]:
        for index, (bone, path) in enumerate(channels):
            if path == "location":
                sample[index] = tuple(value * scale for value in sample[index])
        first = channels.index((root, "location"))
        moved = root_change @ Matrix.LocRotScale(Vector(sample[first]), Quaternion(sample[first + 1]),
                                                 Vector(sample[first + 2]))
        sample[first:first + 3] = [tuple(part) for part in moved.decompose()]
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    armature.animation_data.action = action
    for index, (bone, path) in enumerate(channels):
        previous = None
        for frame, sample in enumerate(clips[name]):
            value = np.array(sample[index])
            # A turn and its opposite in sign are the same: the one nearer to the last, or the clip would spin around.
            if path == "rotation_quaternion" and previous is not None and np.dot(previous, value) < 0:
                value = -value
            previous = value
            setattr(bone, path, value)
            bone.keyframe_insert(path, frame=frame, group=bone.name)
    print("Clip", name, len(clips[name]), "frames")


def set_from_keys(name):
    def set_pose(time):
        pose(*frame_at(CLIPS[name], time))
        if name == "Leap":
            # The game itself lifts the body of a leaping dog: the clip stays on the ground.
            lowest = float(skin_points()[:, 2].min())
            if lowest > 0.0:
                move_root(Matrix.Translation((0.0, 0.0, -lowest)))
    return set_pose


for name, keys in CLIPS.items():
    sample_clip(name, keys[-1][0], set_from_keys(name))


# Standing with its head up, looking about: the end of the idle of the model (its beginning sniffs the ground), there and
# back again, slowing down at both ends.
def set_idle(time):
    pose("idle", 59.5 + 11.5 * math.cos(2.0 * math.pi * time / 2.4))


sample_clip("Idle", 2.4, set_idle)


# Falling over on its side, its paws giving way. For a dog that is not thrown about by the physics.
def set_death(time):
    t = min(time / 0.55, 1.0)
    pose("hit 2", 5.0 * min(time / 0.15, 1.0))
    move_root(Matrix.Rotation(math.radians(88.0) * t * t, 4, 'Y'))
    move_root(Matrix.Translation((0.0, 0.0, -float(skin_points()[:, 2].min()))))


sample_clip("Death", 0.7, set_death)

pose("walk", 0.0)
points = skin_points()
standing_height = float(points[:, 2].max() - points[:, 2].min())
standing_pelvis = armature.matrix_world @ armature.pose.bones["Bip01 Pelvis_02"].matrix

# The turn and the size go into the bones and the skin themselves: the game takes a skeleton in meters, with nothing above
# it. The moves of the bones, given in the old units, get as much longer as the bones.
for action in list(bpy.data.actions):
    bpy.data.actions.remove(action)
for bone in armature.pose.bones:
    bone.matrix_basis = Matrix()
bpy.context.view_layer.update()
skeleton_world, skin_world = armature.matrix_world.copy(), dog.matrix_world.copy()
size = skeleton_world.to_scale()
assert max(size) / min(size) < 1.001, "the skeleton is stretched"
dog.data.transform(skin_world)
armature.data.transform(skeleton_world)
armature.matrix_world = Matrix()
dog.matrix_parent_inverse = Matrix()
dog.matrix_world = Matrix()
bpy.context.view_layer.update()

# The pose the skin was bound in lies 40 m away from the clips and looks elsewhere, and the game puts a model in its place
# by the box of that very pose. So it is turned and moved, skin and skeleton together, to where the dog stands: the middle
# of its box to the middle of the standing dog, whose paws are on the ground.
root_rest = armature.data.bones[root.name].matrix_local.copy()
bound = armature.data.bones["Bip01 Pelvis_02"].matrix_local
place = (standing_pelvis @ bound.inverted()).to_quaternion().to_matrix().to_4x4()
dog.data.transform(place)
points = np.array([vertex.co for vertex in dog.data.vertices])
low, high = points.min(axis=0), points.max(axis=0)
shift = Matrix.Translation((-(low[0] + high[0]) / 2, -(low[1] + high[1]) / 2,
                            (standing_height - low[2] - high[2]) / 2))
dog.data.transform(shift)
armature.data.transform(shift @ place)
print("Size as bound", high - low)
root_change = (shift @ place @ root_rest).inverted() @ root_rest
for name in clips:
    write_clip(name, size.x, root_change)
pose("Walk", 0)
points = skin_points()
print("Size in the game", points.max(axis=0) - points.min(axis=0), "lowest", points[:, 2].min())

# How fast the ground runs under the paws of a walking and of a running dog at animation speed 1 (for DogSettings): the
# speed of the lowest paw backwards while it is down. In the game times Gameplay::DogScale.
for name in ("Walk", "Run"):
    paws = [bone.name for bone in armature.pose.bones if "Hand" in bone.name or bone.name.split("_")[0].endswith("Toe0")]
    last = bpy.data.actions[name].frame_range[1]
    speeds = []
    before = None
    for frame in range(int(last) + 1):
        pose(name, frame)
        now = {paw: head_of(paw) for paw in paws}
        if before is not None:
            lowest = min(paws, key=lambda paw: now[paw].z)
            speeds.append((before[lowest].y - now[lowest].y) * RATE)
        before = now
    print("Ground speed", name, round(float(np.median(speeds)), 2), "m/s")

# ---------- 3. the texture ----------
image = [node.image for node in dog.data.materials[0].node_tree.nodes if node.type == 'TEX_IMAGE'][0]
size = image.size[0]
pixels = np.array(image.pixels[:], dtype=np.float32).reshape(size, size, 4)
step = size // TEXTURE_SIZE
color = pixels.reshape(TEXTURE_SIZE, step, TEXTURE_SIZE, step, 4).mean(axis=(1, 3))
grain = 1.0 + (np.random.default_rng(4).random((TEXTURE_SIZE, TEXTURE_SIZE, 1)) - 0.5) * 0.16
color[..., :3] = np.round(np.clip(color[..., :3] * grain, 0.0, 1.0) * 20.0) / 20.0
color[..., 3] = 1.0
small = bpy.data.images.new("Dog", TEXTURE_SIZE, TEXTURE_SIZE)
small.pixels[:] = color.ravel()
small.pack()

material = bpy.data.materials.new("Dog")
material.use_nodes = True
nodes = material.node_tree.nodes
texture = nodes.new('ShaderNodeTexImage')
texture.image = small
material.node_tree.links.new(texture.outputs["Color"], nodes["Principled BSDF"].inputs["Base Color"])
nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.85
dog.data.materials[0] = material

scene.render.fps = RATE
pose("Idle", 0)
bpy.ops.export_scene.gltf(filepath=os.path.abspath(TARGET), export_format='GLB', export_animations=True,
                          export_animation_mode='ACTIONS', export_yup=True)
print("Exported", os.path.abspath(TARGET), os.path.getsize(TARGET))
