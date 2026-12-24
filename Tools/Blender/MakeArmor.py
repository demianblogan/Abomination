# Makes the three armors to pick up (see Gameplay/Pickups/PickupKinds.cpp), cuirasses without arms or helmets, each worth
# more than the one before and of its own color: a torn padded coat of green cloth and leather (+25), planks of yellow wood
# tied over leather (+50), steel with red plates and flared shoulders (+100).
#
# Every armor is put together from its real parts (cloth, straps, planks, plates, rivets), all laid on one surface of a
# torso. Their materials are procedures: the dirt gathers in the crevices (ambient occlusion) and the edges are worn (the
# bevel node), so nothing is as smooth as plastic. Cycles bakes them into one texture of 256x256 texels per armor: color,
# normal and roughness with metalness.
#
# The front is glTF +Z, which Blender exports from its -Y. The middle of the box is at the origin.
#
# Run from the repository root (about a minute):
#   blender -b --python Tools/Blender/MakeArmor.py -- [--install] [ArmorSmall ArmorMedium ArmorLarge]
# Writes ArmorSmall.glb, ... to Build/Pickups, or with --install to Assets/Models/Pickups. A picture of them:
# ShowPickups.py.

import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

ROOT = os.getcwd()
ARGUMENTS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUTPUT = (os.path.join(ROOT, "Assets", "Models", "Pickups") if "--install" in ARGUMENTS
          else os.path.join(ROOT, "Build", "Pickups"))
TEXTURE_SIZE = 256


# --- Materials -----------------------------------------------------------------------------------------------------------

def linear(color):
    """An sRGB color, the way it was picked, as the linear values of the nodes."""
    return tuple(c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in color)


class Nodes:
    """A short way to write node trees: every method makes a node and gives its output."""

    def __init__(self, name):
        self.material = bpy.data.materials.new(name)
        self.material.use_nodes = True
        self.tree = self.material.node_tree
        self.tree.nodes.clear()
        self.position = self.make("ShaderNodeTexCoord").outputs["Object"]

    def make(self, kind, **settings):
        node = self.tree.nodes.new(kind)
        for key, value in settings.items():
            setattr(node, key, value)
        return node

    def put(self, socket, value):
        if isinstance(value, bpy.types.NodeSocket):
            self.tree.links.new(value, socket)
        elif isinstance(value, tuple) and len(value) == 3 and socket.type == "RGBA":
            socket.default_value = (*value, 1.0)
        else:
            socket.default_value = value

    def math(self, operation, a, b=0.0, clamp=False):
        node = self.make("ShaderNodeMath", operation=operation, use_clamp=clamp)
        self.put(node.inputs[0], a)
        self.put(node.inputs[1], b)
        return node.outputs[0]

    def noise(self, scale, stretch=(1.0, 1.0, 1.0), detail=3.0):
        """0..1, about 0.5; stretch: how much finer it is along x, y and z."""
        mapping = self.make("ShaderNodeMapping")
        self.put(mapping.inputs["Vector"], self.position)
        mapping.inputs["Scale"].default_value = stretch
        node = self.make("ShaderNodeTexNoise")
        self.put(node.inputs["Vector"], mapping.outputs[0])
        node.inputs["Scale"].default_value = scale
        node.inputs["Detail"].default_value = detail
        return node.outputs[0]

    def ramp(self, value, low, high):
        """0 at low, 1 at high, straight between."""
        node = self.make("ShaderNodeMapRange", clamp=True)
        self.put(node.inputs["Value"], value)
        node.inputs["From Min"].default_value = low
        node.inputs["From Max"].default_value = high
        return node.outputs[0]

    def mix(self, share, a, b, blend="MIX"):
        node = self.make("ShaderNodeMix", data_type="RGBA", blend_type=blend)
        self.put(node.inputs[0], share)
        self.put(node.inputs[6], a)
        self.put(node.inputs[7], b)
        return node.outputs[2]

    def mix_value(self, share, a, b):
        node = self.make("ShaderNodeMix", data_type="FLOAT")
        self.put(node.inputs[0], share)
        self.put(node.inputs[2], a)
        self.put(node.inputs[3], b)
        return node.outputs[0]

    def crevices(self, distance=0.05):
        """1 in the open, 0 deep between things."""
        node = self.make("ShaderNodeAmbientOcclusion", samples=16)
        node.inputs["Distance"].default_value = distance
        return node.outputs["AO"]

    def edges(self, radius=0.005):
        """1 at the edges of a part, 0 on its flat faces: where the normal of a rounded copy turns away from its own."""
        bevel = self.make("ShaderNodeBevel", samples=8)
        bevel.inputs["Radius"].default_value = radius
        geometry = self.make("ShaderNodeNewGeometry")
        dot = self.make("ShaderNodeVectorMath", operation="DOT_PRODUCT")
        self.put(dot.inputs[0], bevel.outputs[0])
        self.put(dot.inputs[1], geometry.outputs["Normal"])
        return self.ramp(self.math("SUBTRACT", 1.0, dot.outputs["Value"]), 0.02, 0.22)

    def tint(self):
        """The random number of the part (0..1), so no two planks are the same."""
        node = self.make("ShaderNodeVertexColor", layer_name="Tint")
        separate = self.make("ShaderNodeSeparateColor")
        self.put(separate.inputs[0], node.outputs["Color"])
        return separate.outputs["Red"]


class Surface:
    """A material before it is baked: its color, roughness, metalness and height, as outputs of nodes or plain values."""

    def __init__(self, nodes, color, roughness, metal, height, bump):
        self.nodes, self.color, self.roughness, self.metal, self.height, self.bump = (nodes, color, roughness, metal, height,
                                                                                      bump)

    def show(self, what):
        """Makes the material shine with one of its values, for Cycles to bake, or shade with its bumps."""
        nodes = self.nodes
        output = nodes.tree.nodes.get("Out") or nodes.make("ShaderNodeOutputMaterial")
        output.name = "Out"
        if what == "normal":
            shader = nodes.make("ShaderNodeBsdfDiffuse")
            bump = nodes.make("ShaderNodeBump")
            bump.inputs["Strength"].default_value = self.bump
            bump.inputs["Distance"].default_value = 0.004
            nodes.put(bump.inputs["Height"], self.height)
            nodes.put(shader.inputs["Normal"], bump.outputs[0])
        else:
            shader = nodes.make("ShaderNodeEmission")
            if what == "color":
                nodes.put(shader.inputs["Color"], self.color)
            else:
                combine = nodes.make("ShaderNodeCombineColor")
                combine.inputs[0].default_value = 1.0
                nodes.put(combine.inputs[1], self.roughness)
                nodes.put(combine.inputs[2], self.metal)
                nodes.put(shader.inputs["Color"], combine.outputs[0])
        nodes.tree.links.new(shader.outputs[0], output.inputs["Surface"])


def grime(nodes, color, dirt=(0.05, 0.04, 0.03), strength=0.85, distance=0.05):
    """The color with dirt in the crevices."""
    share = nodes.math("MULTIPLY", nodes.math("SUBTRACT", 1.0, nodes.ramp(nodes.crevices(distance), 0.25, 0.85)), strength)
    return nodes.mix(share, color, linear(dirt))


def cloth(name, dark, light, stain):
    """Coarse cloth: faded in patches, stained, frayed pale at its edges."""
    n = Nodes(name)
    fine = n.noise(170.0, (1.0, 1.0, 2.2), 1.0)
    color = n.mix(n.ramp(n.noise(9.0), 0.3, 0.7), linear(dark), linear(light))
    color = n.mix(n.math("MULTIPLY", n.ramp(n.noise(6.0, (1, 1, 0.6)), 0.55, 0.68), 0.75), color, linear(stain))
    color = n.mix(n.math("MULTIPLY", n.edges(0.007), 0.35), color, linear(tuple(min(c * 1.5, 1.0) for c in light)))
    color = n.mix(0.55, color, n.mix(n.ramp(fine, 0.35, 0.65), (0.45, 0.45, 0.45), (1.25, 1.25, 1.25)), "MULTIPLY")
    return Surface(n, grime(n, color), 0.95, 0.0, fine, 0.5)


def leather(name, dark, light):
    n = Nodes(name)
    grain = n.noise(75.0, detail=5.0)
    color = n.mix(n.ramp(n.math("ADD", n.math("MULTIPLY", n.noise(14.0), 0.7), n.math("MULTIPLY", n.tint(), 0.3)), 0.3, 0.7),
                  linear(dark), linear(light))
    color = n.mix(n.math("MULTIPLY", n.edges(), 0.65), color, linear(tuple(min(c * 1.75, 1.0) for c in light)))
    color = n.mix(0.5, color, n.mix(n.ramp(grain, 0.35, 0.65), (0.5, 0.5, 0.5), (1.2, 1.2, 1.2)), "MULTIPLY")
    return Surface(n, grime(n, color), n.mix_value(grain, 0.5, 0.75), 0.0, grain, 0.45)


def wood(name, dark, light):
    """Planks: long grain up the board, cracks, every board of its own shade, the ends and edges broken pale."""
    n = Nodes(name)
    grain = n.noise(16.0, (6.0, 6.0, 0.45), 4.0)
    cracks = n.ramp(n.noise(11.0, (9.0, 9.0, 0.35), 2.0), 0.60, 0.67)
    color = n.mix(n.ramp(grain, 0.32, 0.68), linear(dark), linear(light))
    color = n.mix(0.8, color, n.mix(n.tint(), (0.62, 0.60, 0.58), (1.25, 1.22, 1.15)), "MULTIPLY")
    color = n.mix(n.math("MULTIPLY", cracks, 0.8), color, linear((0.12, 0.08, 0.04)))
    color = n.mix(n.math("MULTIPLY", n.edges(0.005), 0.55), color, linear((0.72, 0.58, 0.34)))
    return Surface(n, grime(n, color, strength=0.9), 0.85, 0.0, n.math("SUBTRACT", grain, cracks), 0.9)


def metal(name, color, polished, rust=(0.23, 0.12, 0.06), rusted=0.5, roughness=0.38):
    """Hammered metal: uneven, darker in patches, bright at its edges, rust where the damp stays."""
    n = Nodes(name)
    dents = n.noise(26.0, detail=1.5)
    scratches = n.ramp(n.noise(30.0, (7.0, 7.0, 0.8), 2.0), 0.60, 0.72)
    base = n.mix(n.ramp(n.noise(10.0, detail=4.0), 0.3, 0.7), linear(tuple(c * 0.68 for c in color)), linear(color))
    base = n.mix(n.math("MULTIPLY", scratches, 0.4), base, linear(polished))
    edges = n.edges()
    base = n.mix(n.math("MULTIPLY", edges, 0.85), base, linear(polished))
    damp = n.math("MULTIPLY", n.math("SUBTRACT", 1.0, n.ramp(n.crevices(0.045), 0.35, 0.95)), n.ramp(n.noise(28.0), 0.35, 0.6))
    rusty = n.math("MULTIPLY", damp, rusted, clamp=True)
    base = n.mix(rusty, base, linear(rust))
    return Surface(n, grime(n, base, strength=0.7), n.mix_value(rusty, roughness, 0.9), n.mix_value(rusty, 0.8, 0.0), dents,
                   0.35)


def lacquer(name, dark, light, under):
    """Metal painted long ago: the paint deep and uneven, chipped off its edges down to the steel."""
    n = Nodes(name)
    dents = n.noise(24.0, detail=1.5)
    color = n.mix(n.ramp(n.noise(12.0, detail=4.0), 0.32, 0.68), linear(dark), linear(light))
    chips = n.math("MAXIMUM", n.ramp(n.math("ADD", n.edges(0.006), n.math("MULTIPLY", n.noise(60.0), 0.9)), 0.95, 1.1),
                   n.ramp(n.noise(34.0, (3.0, 3.0, 1.0), 3.0), 0.69, 0.72))
    color = n.mix(chips, color, linear(under))
    return Surface(n, grime(n, color, dirt=(0.05, 0.015, 0.01), strength=0.8), n.mix_value(chips, 0.36, 0.42),
                   n.mix_value(chips, 0.25, 0.8), n.math("SUBTRACT", dents, chips), 0.4)


def plain(name, color):
    n = Nodes(name)
    return Surface(n, n.mix(n.ramp(n.noise(20.0), 0.3, 0.7), linear(tuple(c * 0.6 for c in color)), linear(color)), 0.95, 0.0,
                   n.noise(40.0), 0.2)


# --- The torso everything is laid on -------------------------------------------------------------------------------------

def follow(points, height):
    """The value at height, straight between the points (height, value)."""
    for (z0, v0), (z1, v1) in zip(points, points[1:]):
        if height <= z1:
            return v0 + (v1 - v0) * max(height - z0, 0.0) / (z1 - z0)
    return points[-1][1]


# Wide at the shoulders, narrow at the waist: a V, as the armors of Quake are.
WIDTH = [(-0.05, 0.128), (0.0, 0.126), (0.07, 0.132), (0.15, 0.158), (0.24, 0.187), (0.32, 0.200), (0.39, 0.196), (0.45, 0.176)]
DEPTH = [(-0.05, 0.094), (0.0, 0.092), (0.07, 0.096), (0.15, 0.112), (0.24, 0.132), (0.31, 0.134), (0.38, 0.110), (0.45, 0.058)]


def torso(angle, height, swell=1.0):
    """The surface of the torso: angle 0 is the front, positive to the reader's right. swell: how much of the breast."""
    wide, deep = follow(WIDTH, height), follow(DEPTH, height)
    s, c = math.sin(angle), math.cos(angle)
    # A little squarer than an ellipse, like a chest.
    x = math.copysign(abs(s) ** 0.82, s) * wide
    y = -math.copysign(abs(c) ** 0.82, c) * deep
    if c > 0.0:
        breast = math.exp(-((height - 0.275) / 0.075) ** 2) * math.exp(-((abs(angle) - 0.62) / 0.42) ** 2)
        y *= 1.0 + 0.15 * swell * breast
    else:
        blades = math.exp(-((height - 0.30) / 0.08) ** 2) * math.exp(-((math.pi - abs(angle) - 0.7) / 0.4) ** 2)
        y *= 1.0 + 0.08 * swell * blades
    return Vector((x, y, height))


class Sheet:
    """The front or the back of the cuirass: side runs from -1 to 1 over it, up from its foot (0) to its top (1). It ends at
    the holes of the arms and at the neck."""

    def __init__(self, is_front, neck, foot=0.0, point=0.03, swell=1.0):
        self.is_front, self.neck, self.foot, self.point, self.swell = is_front, neck, foot, point, swell

    def __call__(self, side, up, offset=0.0):
        half = math.radians(follow([(0.0, 87), (0.48, 87), (0.60, 72), (0.75, 57), (1.0, 51)], up))
        dip = 0.5 + 0.5 * math.cos(math.pi * min(abs(side) / 0.62, 1.0))
        top = 0.448 - self.neck * dip
        foot = self.foot - self.point * (1.0 - min(abs(side), 1.0)) ** 1.5
        height = foot + (top - foot) * up

        def at(angle, z):
            return torso(angle if self.is_front else math.pi - angle, z, self.swell)

        angle = side * half
        spot = at(angle, height)
        if offset != 0.0:
            along = at(angle + 0.02, height) - at(angle - 0.02, height)
            above = at(angle, height + 0.006) - at(angle, height - 0.006)
            normal = along.cross(above).normalized()
            spot += normal * (offset if self.is_front else -offset)
        return spot


class Builder:
    """Collects the parts of an armor: every part a mesh of its own with a thickness and rounded edges."""

    def __init__(self, name, materials):
        self.name = name
        self.surfaces = materials
        self.parts = []

    def add(self, bm, material, thickness=0.0, bevel=0.0, inner=None, smooth=True, both_ways=False):
        """thickness: grown inwards from the faces of bm; inner: the material of the inside."""
        mesh = bpy.data.meshes.new("Part")
        bm.to_mesh(mesh)
        bm.free()
        obj = bpy.data.objects.new("Part", mesh)
        bpy.context.collection.objects.link(obj)
        for name in self.surfaces:
            mesh.materials.append(self.surfaces[name].nodes.material)
        names = list(self.surfaces)
        for polygon in mesh.polygons:
            polygon.material_index = names.index(material)
            polygon.use_smooth = smooth
        if thickness > 0.0:
            solidify = obj.modifiers.new("Solidify", "SOLIDIFY")
            solidify.thickness = thickness
            solidify.offset = 0.0 if both_ways else -1.0
            solidify.material_offset = names.index(inner) - names.index(material) if inner else 0
        if bevel > 0.0:
            modifier = obj.modifiers.new("Bevel", "BEVEL")
            modifier.width = bevel
            modifier.segments = 1
            modifier.limit_method = "ANGLE"
            modifier.angle_limit = math.radians(50)
        bpy.context.view_layer.objects.active = obj
        bpy.ops.object.select_all(action="DESELECT")
        obj.select_set(True)
        for modifier in list(obj.modifiers):
            bpy.ops.object.modifier_apply(modifier=modifier.name)
        tint = obj.data.color_attributes.new("Tint", "FLOAT_COLOR", "POINT")
        value = random.random()
        for item in tint.data:
            item.color = (value, value, value, 1.0)
        self.parts.append(obj)
        return obj

    def patch(self, sheet, sides, ups, offset, material, columns=8, rows=6, thickness=0.012, bevel=0.003, inner=None,
              shape=None, relief=None):
        """A piece of the sheet: from sides[0] to sides[1] over it and from ups[0] to ups[1], offset meters over it.
        shape(a, b): moves the point (a, b) of the piece (0..1 both), for edges that are not straight; relief(a, b): more
        offset."""
        bm = bmesh.new()
        grid = []
        for row in range(rows + 1):
            line = []
            for column in range(columns + 1):
                a, b = column / columns, row / rows
                move = shape(a, b) if shape else (0.0, 0.0)
                side = sides[0] + (sides[1] - sides[0]) * (a + move[0])
                up = ups[0] + (ups[1] - ups[0]) * (b + move[1])
                line.append(bm.verts.new(sheet(side, up, offset + (relief(a, b) if relief else 0.0))))
            grid.append(line)
        for row in range(rows):
            for column in range(columns):
                corners = [grid[row][column], grid[row][column + 1], grid[row + 1][column + 1], grid[row + 1][column]]
                bm.faces.new(corners if sheet.is_front else corners[::-1])
        return self.add(bm, material, thickness, bevel, inner)

    def grid(self, point, columns, rows, material, thickness=0.01, bevel=0.003, inner=None, flip=False):
        """Any surface: point(a, b), both from 0 to 1."""
        bm = bmesh.new()
        verts = [[bm.verts.new(point(column / columns, row / rows)) for column in range(columns + 1)]
                 for row in range(rows + 1)]
        for row in range(rows):
            for column in range(columns):
                corners = [verts[row][column], verts[row][column + 1], verts[row + 1][column + 1], verts[row + 1][column]]
                bm.faces.new(corners[::-1] if flip else corners)
        return self.add(bm, material, thickness, bevel, inner)

    def box(self, matrix, size, material, bevel=0.003):
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        bmesh.ops.transform(bm, matrix=matrix @ Matrix.Diagonal((*size, 1.0)), verts=bm.verts)
        return self.add(bm, material, bevel=bevel, smooth=False)

    def rivet(self, spot, normal, material, radius=0.007):
        """The round head of a rivet on the surface."""
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=True, segments=7, radius1=radius, radius2=radius * 0.45, depth=radius * 0.8)
        turn = Vector((0, 0, 1)).rotation_difference(normal).to_matrix().to_4x4()
        bmesh.ops.transform(bm, matrix=Matrix.Translation(spot + normal * radius * 0.35) @ turn, verts=bm.verts)
        return self.add(bm, material, smooth=False)

    def rivet_on(self, sheet, side, up, offset, material, radius=0.007):
        spot = sheet(side, up, offset)
        self.rivet(spot, (sheet(side, up, offset + 0.01) - spot).normalized(), material, radius)

    def rope(self, points, radius, material, segments=5):
        """A round cord through the points."""
        bm = bmesh.new()
        rings = []
        for index, point in enumerate(points):
            ahead = points[min(index + 1, len(points) - 1)] - points[max(index - 1, 0)]
            turn = Vector((0, 0, 1)).rotation_difference(ahead.normalized()).to_matrix()
            rings.append([bm.verts.new(point + turn @ Vector((math.cos(2 * math.pi * k / segments) * radius,
                                                              math.sin(2 * math.pi * k / segments) * radius, 0)))
                          for k in range(segments)])
        for low, high in zip(rings, rings[1:]):
            for k in range(segments):
                bm.faces.new((low[k], low[(k + 1) % segments], high[(k + 1) % segments], high[k]))
        bm.faces.new(rings[0][::-1])
        bm.faces.new(rings[-1])
        return self.add(bm, material)

    def shoulder(self, side, rise, reach, half, material, start=0.118, level=0.462, spike=0.0, thickness=0.011, curve=0.095,
                 columns=8, rows=5, inner=None):
        """A guard over a shoulder: it grows from the neck outwards by reach, flares up by rise, falls to the front and to
        the back; spike: how much its middle runs out into a point."""
        def point(a, b):
            across = 2.0 * a - 1.0
            out = b * (reach + spike * (1.0 - abs(across)) ** 1.4)
            narrow = 1.0 - 0.18 * b
            return Vector((side * (start + out), across * half * narrow,
                           level + rise * b ** 1.7 - 0.020 * math.sin(math.pi * b) - curve * abs(across) ** 2.1))

        return self.grid(point, columns, rows, material, thickness, inner=inner, flip=side > 0)

    def straps_over(self, material, thickness=0.012, width=(0.088, 0.137)):
        """The bands over the shoulders that hold the front and the back together."""
        for side in (-1, 1):
            def point(a, b):
                angle = (b - 0.5) * math.pi * 1.05
                x = width[0] + (width[1] - width[0]) * a
                return Vector((side * x, math.sin(angle) * 0.060, 0.424 + math.cos(angle) * 0.044 - (x - 0.088) * 0.25))

            self.grid(point, 2, 7, material, thickness, flip=side < 0)

    # --- The end: one mesh, one texture ---

    def finish(self):
        bpy.ops.object.select_all(action="DESELECT")
        for obj in self.parts:
            obj.select_set(True)
        bpy.context.view_layer.objects.active = self.parts[0]
        bpy.ops.object.join()
        obj = bpy.context.object
        obj.name = obj.data.name = self.name
        corners = [vertex.co for vertex in obj.data.vertices]
        low = Vector([min(corner[axis] for corner in corners) for axis in range(3)])
        high = Vector([max(corner[axis] for corner in corners) for axis in range(3)])
        obj.data.transform(Matrix.Translation(-(low + high) / 2.0))

        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.smart_project(angle_limit=math.radians(62), island_margin=0.006, area_weight=0.6)
        bpy.ops.object.mode_set(mode="OBJECT")

        images = {}
        for what in ("color", "surface", "normal"):
            image = bpy.data.images.new(f"{self.name}_{what}", TEXTURE_SIZE, TEXTURE_SIZE, alpha=False,
                                        is_data=what != "color")
            for surface in self.surfaces.values():
                surface.show(what)
                nodes = surface.nodes.tree.nodes
                target = nodes.get("Target") or surface.nodes.make("ShaderNodeTexImage")
                target.name = "Target"
                target.image = image
                nodes.active = target
            bpy.ops.object.bake(type="NORMAL" if what == "normal" else "EMIT", margin=3)
            image.pack()
            images[what] = image

        material = bpy.data.materials.new(self.name)
        material.use_nodes = True
        nodes, links = material.node_tree.nodes, material.node_tree.links
        shader = nodes["Principled BSDF"]

        def texture(image):
            node = nodes.new("ShaderNodeTexImage")
            node.image = image
            node.interpolation = "Closest"
            return node.outputs["Color"]

        links.new(texture(images["color"]), shader.inputs["Base Color"])
        separate = nodes.new("ShaderNodeSeparateColor")
        links.new(texture(images["surface"]), separate.inputs["Color"])
        links.new(separate.outputs["Green"], shader.inputs["Roughness"])
        links.new(separate.outputs["Blue"], shader.inputs["Metallic"])
        normal_map = nodes.new("ShaderNodeNormalMap")
        links.new(texture(images["normal"]), normal_map.inputs["Color"])
        links.new(normal_map.outputs["Normal"], shader.inputs["Normal"])
        obj.data.materials.clear()
        obj.data.materials.append(material)
        for polygon in obj.data.polygons:
            polygon.material_index = 0
        while obj.data.color_attributes:
            obj.data.color_attributes.remove(obj.data.color_attributes[0])

        size = high - low
        triangles = sum(len(polygon.vertices) - 2 for polygon in obj.data.polygons)
        print(f"ARMOR {self.name}: {size.x:.2f} x {size.y:.2f} x {size.z:.2f} m, {triangles} triangles")
        bpy.ops.export_scene.gltf(filepath=os.path.join(OUTPUT, self.name + ".glb"), use_selection=True, export_format="GLB",
                                  export_yup=True, export_animations=False)
        bpy.data.objects.remove(obj)


# --- The armors ----------------------------------------------------------------------------------------------------------

def make_small():
    """A padded coat of green cloth, its hem torn, a leather yoke on one shoulder, a belt slung across, a patch sewn on."""
    model = Builder("ArmorSmall", {
        "Cloth": cloth("Cloth", (0.17, 0.215, 0.10), (0.30, 0.345, 0.17), (0.13, 0.11, 0.06)),
        "Patch": cloth("Patch", (0.33, 0.29, 0.19), (0.46, 0.41, 0.28), (0.20, 0.13, 0.08)),
        "Leather": leather("Leather", (0.17, 0.095, 0.05), (0.33, 0.195, 0.10)),
        "Iron": metal("Iron", (0.28, 0.27, 0.25), (0.52, 0.50, 0.46), rusted=0.9),
        "Cord": plain("Cord", (0.55, 0.47, 0.32)),
        "Lining": plain("Lining", (0.13, 0.12, 0.075)),
    })
    front, back = Sheet(True, 0.135, -0.03, 0.0, 0.5), Sheet(False, 0.045, -0.03, 0.0, 0.5)
    for sheet in (front, back):
        torn = [random.uniform(-0.10, 0.045) for _ in range(23)]

        def quilted(a, b):
            # Padding between seams that run up the coat; flat at the hem.
            return 0.011 * abs(math.sin(a * math.pi * 7.0)) ** 0.6 * min(b * 5.0, 1.0)

        model.patch(sheet, (-1.0, 1.0), (0.0, 1.0), 0.0, "Cloth", 22, 9, 0.013, 0.0, "Lining",
                    shape=lambda a, b: (0.0, torn[round(a * 22)] * (1.0 - b) ** 3), relief=quilted)
    model.straps_over("Cloth", 0.016, (0.090, 0.150))

    # The yoke of leather over one shoulder, two layers, and a rag of the sleeve left on the other.
    model.shoulder(1, -0.035, 0.090, 0.112, "Leather", start=0.082, level=0.482, thickness=0.010, curve=0.085)
    model.shoulder(1, -0.030, 0.058, 0.088, "Leather", start=0.080, level=0.497, thickness=0.010, curve=0.066, rows=4)
    model.shoulder(-1, -0.070, 0.060, 0.095, "Cloth", start=0.130, level=0.462, spike=-0.035, thickness=0.010, curve=0.075)

    # The belt over the waist and the one slung from the shoulder to the hip, in front and behind.
    for sheet in (front, back):
        model.patch(sheet, (-1.04, 1.04), (0.135, 0.225), 0.016, "Leather", 14, 1, 0.009, 0.0025)
        mirror = 1.0 if sheet.is_front else -1.0
        model.patch(sheet, (0.72 * mirror, -0.93 * mirror) if sheet.is_front else (-0.93 * mirror, 0.72 * mirror), (0.0, 1.0),
                    0.020, "Leather", 12, 1, 0.009, 0.0025,
                    shape=lambda a, b, s=sheet: (0.0, (0.94 - 0.70 * (a if s.is_front else 1.0 - a)) - b + b * 0.115))
    # Buckles.
    for side, up in ((0.08, 0.18), (-0.16, 0.565)):
        spot = front(side, up, 0.026)
        normal = (front(side, up, 0.04) - spot).normalized()
        turn = Vector((0, -1, 0)).rotation_difference(normal).to_matrix().to_4x4()
        tilt = Matrix.Rotation(0.0 if up < 0.3 else math.radians(42), 4, "Y")
        for x, z, width, height in ((-0.021, 0, 0.009, 0.056), (0.021, 0, 0.009, 0.056), (0, 0.024, 0.05, 0.009),
                                    (0, -0.024, 0.05, 0.009), (0.004, 0, 0.045, 0.006)):
            model.box(Matrix.Translation(spot) @ turn @ tilt @ Matrix.Translation((x, 0, z)), (width, 0.008, height), "Iron",
                      0.002)
    # The patch, its stitches, and the lacing at the throat.
    model.patch(front, (0.22, 0.60), (0.27, 0.47), 0.013, "Patch", 4, 4, 0.006, 0.0,
                shape=lambda a, b: (0.10 * (b - 0.5), 0.10 * (a - 0.5)))
    for step in range(4):
        for a, b in ((0.22, 0.29 + step * 0.05), (0.61, 0.28 + step * 0.05)):
            model.rope([front(a - 0.035, b, 0.017), front(a + 0.035, b + 0.012, 0.017)], 0.0024, "Cord", 4)
    for step in range(3):
        up = 0.70 + step * 0.095
        for turn in (-1, 1):
            model.rope([front(-0.10 * turn, up, 0.014), front(0.0, up + 0.04, 0.020), front(0.10 * turn, up + 0.08, 0.014)],
                       0.0032, "Cord", 4)
    return model.finish()


def make_medium():
    """Planks of yellow wood nailed side by side onto two iron bands over a leather coat, boards on the shoulders, rope."""
    model = Builder("ArmorMedium", {
        "Wood": wood("Wood", (0.36, 0.23, 0.075), (0.66, 0.475, 0.19)),
        "Leather": leather("Leather", (0.115, 0.07, 0.04), (0.225, 0.135, 0.075)),
        "Iron": metal("Iron", (0.25, 0.24, 0.23), (0.50, 0.48, 0.44), rusted=0.9),
        "Rope": plain("Rope", (0.60, 0.51, 0.34)),
        "Lining": plain("Lining", (0.10, 0.065, 0.04)),
    })
    front, back = Sheet(True, 0.105, -0.005, 0.0, 0.7), Sheet(False, 0.045, -0.005, 0.0, 0.7)
    for sheet in (front, back):
        model.patch(sheet, (-1.0, 1.0), (0.0, 1.0), 0.0, "Leather", 14, 8, 0.012, 0.003, "Lining")
        # The planks: of different length, one split, a finger apart.
        count = 7
        for index in range(count):
            left = -0.93 + 1.86 * index / count
            right = left + 1.86 / count - 0.035
            middle = abs((left + right) / 2.0)
            low = random.uniform(-0.05, 0.035)
            high = (0.93 if middle > 0.35 else 0.90) + random.uniform(-0.05, 0.02)
            slope = random.uniform(-0.03, 0.03)
            # The ends sawn askew, and broken in steps.
            broken = [random.uniform(-0.016, 0.016) for _ in range(4)]
            model.patch(sheet, (left, right), (low, high), 0.015, "Wood", 3, 7, 0.015, 0.0030,
                        shape=lambda a, b, e=broken, s=slope: (
                            0.0, (e[round(a * 3)] + s * (a - 0.5)) * (1 if b in (0.0, 1.0) else 0)))
        # Two bands of iron over them, a nail in every plank.
        for up in (0.21, 0.60):
            model.patch(sheet, (-1.03, 1.03), (up - 0.034, up + 0.034), 0.0215, "Iron", 14, 1, 0.007, 0.002)
            for index in range(count):
                model.rivet_on(sheet, -0.93 + 1.86 * (index + 0.5) / count - 0.017, up, 0.0215, "Iron", 0.0075)
    model.straps_over("Leather", 0.014, (0.088, 0.145))

    # Three boards on each shoulder like shingles, the lowest the longest, tied with rope at the neck.
    for side in (-1, 1):
        for layer in range(3):
            start, reach, half = 0.225 - layer * 0.052, 0.082, 0.112 - layer * 0.012
            level = 0.455 + layer * 0.020

            def board(a, b, start=start, reach=reach, half=half, level=level, skew=random.uniform(-0.012, 0.012)):
                across = 2.0 * a - 1.0
                return Vector((side * (start + reach * b + skew * across), across * half,
                               level + 0.012 * b - 0.080 * abs(across) ** 2.4))

            model.grid(board, 8, 1, "Wood", 0.014, 0.003, flip=side > 0)
            for across in (-0.62, 0.62):
                spot = board((across + 1.0) / 2.0, 0.25)
                model.rivet(spot + Vector((0, 0, 0.001)), Vector((0, across * 0.55, 1)).normalized(), "Iron", 0.007)
        for shift in (0.0, 0.013):
            loop = [Vector((side * (0.112 + shift), math.sin(k * math.pi / 8 * 1.1 - math.pi * 0.55) * 0.075,
                            0.432 + math.cos(k * math.pi / 8 * 1.1 - math.pi * 0.55) * 0.075)) for k in range(9)]
            model.rope(loop, 0.0058, "Rope")
    # A rope round the waist, knotted, its ends hanging.
    ring = [torso(2 * math.pi * k / 20, 0.030) * 1.0 for k in range(21)]
    model.rope([Vector((p.x * 1.26, p.y * 1.32, p.z)) for p in ring], 0.0070, "Rope")
    model.rope([Vector((p.x * 1.27, p.y * 1.33, p.z - 0.014)) for p in ring], 0.0070, "Rope")
    foot = front(0.10, 0.03, 0.036)
    for turn in (-1, 1):
        model.rope([foot, foot + Vector((0.012 * turn, -0.010, -0.025)), foot + Vector((0.020 * turn, -0.004, -0.075))], 0.006,
                   "Rope")
    model.box(Matrix.Translation(foot) @ Matrix.Rotation(0.6, 4, "Y"), (0.032, 0.026, 0.026), "Rope", 0.007)
    return model.finish()


def make_large():
    """Steel: red plates riveted over dark ones, clasps of brass down the breast, a collar, shoulders that flare to points."""
    model = Builder("ArmorLarge", {
        "Steel": metal("Steel", (0.42, 0.41, 0.39), (0.74, 0.72, 0.68), rusted=0.45, roughness=0.34),
        "Dark": metal("Dark", (0.21, 0.20, 0.20), (0.50, 0.48, 0.45), rusted=0.5),
        "Red": lacquer("Red", (0.30, 0.025, 0.02), (0.52, 0.06, 0.04), (0.55, 0.53, 0.50)),
        "Brass": metal("Brass", (0.52, 0.37, 0.14), (0.86, 0.67, 0.32), rust=(0.17, 0.17, 0.09), rusted=0.5, roughness=0.32),
        "Leather": leather("Leather", (0.11, 0.065, 0.04), (0.22, 0.13, 0.07)),
        "Lining": plain("Lining", (0.085, 0.06, 0.05)),
    })
    front, back = Sheet(True, 0.085, 0.0, 0.035), Sheet(False, 0.030, 0.0, 0.0)
    for sheet in (front, back):
        model.patch(sheet, (-1.0, 1.0), (0.0, 1.0), 0.0, "Dark", 18, 11, 0.014, 0.004, "Lining")

    def swollen(height):
        """A plate that stands out in its middle and lies down at its edges."""
        return lambda a, b: height * (math.sin(math.pi * a) * math.sin(math.pi * b)) ** 0.5

    # The breast: two plates with their lower corners cut round; the back the same, plainer.
    for sheet, depth in ((front, 0.013), (back, 0.007)):
        for side in (-1, 1):
            def rounded(a, b, side=side):
                outer = a if side > 0 else 1.0 - a
                return 0.0, 0.26 * (outer - 0.15) ** 2 * (1.0 - b) + 0.06 * (1.0 - outer) * (1.0 - b)

            sides = (0.055, 0.90) if side > 0 else (-0.90, -0.055)
            model.patch(sheet, sides, (0.50, 0.865), 0.013, "Red", 8, 6, 0.012, 0.004, shape=rounded, relief=swollen(depth))
        # The belly: three plates over each other, narrower towards the foot, each with a ridge down its middle.
        for layer in range(3):
            up = 0.045 + layer * 0.145
            width = 0.66 + layer * 0.10

            def bowed(a, b):
                return 0.0, -0.30 * math.sin(math.pi * a) + 0.12

            model.patch(sheet, (-width, width), (up, up + 0.180), 0.011 + (2 - layer) * 0.004, "Red", 12, 3, 0.010, 0.0035,
                        shape=bowed, relief=lambda a, b: 0.006 * (1.0 - min(abs(a - 0.5) * 9.0, 1.0)))
            for side in (-1, 1):
                model.rivet_on(sheet, side * (width - 0.075), up + 0.115, 0.012 + (2 - layer) * 0.004, "Brass", 0.0075)
    # The clasps over the seam of the breast.
    for up in (0.60, 0.75):
        spot = front(0.0, up, 0.032)
        tilt = Vector((0, -1, 0)).rotation_difference((front(0.0, up, 0.05) - spot).normalized()).to_matrix().to_4x4()
        model.box(Matrix.Translation(spot) @ tilt, (0.074, 0.014, 0.024), "Brass", 0.005)
        for side in (-1, 1):
            model.box(Matrix.Translation(spot) @ tilt @ Matrix.Translation((side * 0.036, 0.0, 0.0)), (0.016, 0.022, 0.034),
                      "Brass", 0.004)
    # A rolled edge at the neck and at the holes of the arms.
    for sheet in (front, back):
        model.rope([sheet(-0.66 + 1.32 * k / 14, 1.0, 0.002) for k in range(15)], 0.0085, "Steel", 6)
        for side in (-1, 1):
            model.rope([sheet(side, 0.47 + 0.53 * k / 8, 0.0) for k in range(9)], 0.0075, "Steel", 6)
        model.rope([sheet(-1.0 + 2.0 * k / 16, 0.0, 0.0) for k in range(17)], 0.0080, "Steel", 6)
    model.straps_over("Leather", 0.014)
    # The straps at the sides, two on each, with their buckles.
    for side in (-1, 1):
        for height in (0.07, 0.155):
            x = torso(side * math.pi / 2, height).x
            model.box(Matrix.Translation((x + side * 0.004, 0.0, height)), (0.012, 0.085, 0.030), "Leather")
            model.box(Matrix.Translation((x + side * 0.012, -0.020, height)), (0.008, 0.024, 0.040), "Brass")

    # The shoulders: a red guard under a larger one of steel that flares up to a point, a row of rivets along it.
    for side in (-1, 1):
        model.shoulder(side, -0.045, 0.110, 0.118, "Red", start=0.135, level=0.440, spike=0.0, thickness=0.012, curve=0.120,
                       inner="Lining")
        model.shoulder(side, 0.072, 0.135, 0.126, "Steel", start=0.104, level=0.474, spike=0.070, thickness=0.013, curve=0.105,
                       columns=10, rows=6, inner="Dark")
        model.shoulder(side, 0.012, 0.050, 0.100, "Brass", start=0.090, level=0.488, thickness=0.010, curve=0.082, rows=2)
        for step in range(5):
            across = -0.70 + 1.40 * step / 4
            b = 0.52
            out = b * (0.135 + 0.070 * (1.0 - abs(across)) ** 1.4)
            spot = Vector((side * (0.104 + out), across * 0.126 * (1.0 - 0.18 * b),
                           0.474 + 0.072 * b ** 1.7 - 0.020 * math.sin(math.pi * b) - 0.105 * abs(across) ** 2.1))
            normal = Vector((-side * 0.30, math.copysign(abs(across) ** 1.1, across) * 1.5, 1.0)).normalized()
            model.rivet(spot, normal, "Brass", 0.0085)
    return model.finish()


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    os.makedirs(OUTPUT, exist_ok=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 16
    scene.cycles.use_denoising = False
    scene.render.bake.use_selected_to_active = False
    makers = {"ArmorSmall": make_small, "ArmorMedium": make_medium, "ArmorLarge": make_large}
    for index, (name, make) in enumerate(makers.items()):
        if not any(argument in makers for argument in ARGUMENTS) or name in ARGUMENTS:
            # The same rags and planks in every run, whichever armors are made.
            random.seed(100 + index)
            make()


main()
