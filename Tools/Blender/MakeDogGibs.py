# The parts a dog bursts into (see Gameplay/Effects/Gibs.h): its head, legs and hindquarters are cut out of the dog
# model itself along its bones, every cut closed with raw flesh and the stump of a bone; the ribs, the guts and the scraps
# of meat are built here. Every texture is a few texels of dark color, like the rest of the game.
#
# Run from the root of the repository:
#   blender -b --factory-startup --python Tools/Blender/MakeDogGibs.py -- <folder for the .glb files>
# It reads Assets/Models/Enemies/Dog.glb (see PrepareDog.py) and prints where every part was in the dog, from the middle of
# the dog, in the coordinates of the game (see DogParts in Gibs.cpp).

import math
import os
import random
import sys

import bmesh
import bpy
import numpy
from mathutils import Matrix, Vector

DOG = "Assets/Models/Enemies/Dog.glb"

# Which bones (parts of their names) make up which part.
PARTS = {
    "Head": ("Head", "Ponytail", "Neck"),
    "FrontLegLeft": ("L Clavicle", "L UpperArm", "L Forearm", "L Hand"),
    "FrontLegRight": ("R Clavicle", "R UpperArm", "R Forearm", "R Hand"),
    "HindLegLeft": ("L Thigh", "L Calf", "L Foot", "L Toe"),
    "HindLegRight": ("R Thigh", "R Calf", "R Foot", "R Toe"),
    "Chest": ("Spine1",),
    "Rear": ("Pelvis", "Spine_", "Tail"),
}


def make_image(name, size, color_at):
    """An image of size x size texels, color_at(x, y, random) giving each as 0..255 sRGB."""
    source = random.Random(name)
    pixels = numpy.ones((size, size, 4), dtype=numpy.float32)
    for y in range(size):
        for x in range(size):
            pixels[y, x, :3] = [min(255, max(0, channel)) / 255 for channel in color_at(x, y, source)]
    image = bpy.data.images.new(name, size, size)
    image.pixels.foreach_set(pixels.ravel())
    image.pack()
    return image


def make_material(name, image, roughness):
    material = bpy.data.materials.new(name)
    material.use_nodes = True
    nodes = material.node_tree.nodes
    shader = nodes["Principled BSDF"]
    shader.inputs["Roughness"].default_value = roughness
    texture = nodes.new("ShaderNodeTexImage")
    texture.image = image
    texture.interpolation = "Closest"
    material.node_tree.links.new(texture.outputs["Color"], shader.inputs["Base Color"])
    return material


def make_materials():
    """Raw flesh (fibers and fat), bone, guts."""
    def flesh(x, y, source):
        fiber = 0.75 + 0.35 * math.sin(x * 1.3 + 2.0 * math.sin(y * 0.4)) * 0.5 + source.uniform(-0.18, 0.18)
        if source.random() < 0.02:
            return 134, 96, 74
        return 118 * fiber, 18 * fiber, 15 * fiber

    def bone(x, y, source):
        shade = source.uniform(0.75, 1.05)
        if source.random() < 0.28:
            return 104, 26, 20
        return 164 * shade, 140 * shade, 104 * shade

    def guts(x, y, source):
        # Pinched every few texels along the tube (x).
        shade = (0.5 if x % 5 == 0 else 1.0) * (0.6 if y < 7 else 1.0) * source.uniform(0.85, 1.1)
        if source.random() < 0.12:
            return 84, 10, 11
        return 138 * shade, 58 * shade, 50 * shade

    return {
        "flesh": make_material("GibFlesh", make_image("GibFlesh", 24, flesh), 0.9),
        "bone": make_material("GibBone", make_image("GibBone", 12, bone), 0.9),
        "guts": make_material("GibGuts", make_image("GibGuts", 20, guts), 0.85),
    }


def find_middle(vertices):
    """The middle of the box around vertices."""
    points = [vertex.co for vertex in vertices]
    return Vector([(min(p[i] for p in points) + max(p[i] for p in points)) / 2 for i in range(3)])


class Builder:
    """A mesh put together from faces with texture coordinates and materials."""

    def __init__(self, bm=None, materials=()):
        self.bm = bm if bm is not None else bmesh.new()
        self.uv = self.bm.loops.layers.uv.verify()
        self.materials = list(materials)

    def slot(self, material):
        if material not in self.materials:
            self.materials.append(material)
        return self.materials.index(material)

    def face(self, vertices, coordinates, material):
        if len(set(vertices)) < 3:
            return
        try:
            face = self.bm.faces.new(vertices)
        except ValueError:
            return
        face.material_index = self.slot(material)
        face.smooth = False
        for loop, uv in zip(face.loops, coordinates):
            loop[self.uv].uv = uv

    def tube(self, points, radii, sides, material, texels_per_meter=6.0):
        """A tube through points, closed at both ends."""
        rings = []
        length = 0.0
        lengths = []
        side_axis = None
        for index, point in enumerate(points):
            if index > 0:
                length += (point - points[index - 1]).length
            lengths.append(length)
            way = (points[min(index + 1, len(points) - 1)] - points[max(index - 1, 0)]).normalized()
            if side_axis is None:
                side_axis = way.orthogonal().normalized()
            side_axis = (side_axis - way * side_axis.dot(way)).normalized()
            other = way.cross(side_axis)
            rings.append([self.bm.verts.new(point + (side_axis * math.cos(math.tau * k / sides) +
                                                     other * math.sin(math.tau * k / sides)) * radii[index])
                          for k in range(sides)])
        for index in range(len(rings) - 1):
            u0, u1 = lengths[index] * texels_per_meter, lengths[index + 1] * texels_per_meter
            for k in range(sides):
                n = (k + 1) % sides
                self.face([rings[index][k], rings[index][n], rings[index + 1][n], rings[index + 1][k]],
                          [(u0, k / sides), (u0, (k + 1) / sides), (u1, (k + 1) / sides), (u1, k / sides)], material)
        corners = [(0.5 + 0.2 * math.cos(math.tau * k / sides), 0.5 + 0.2 * math.sin(math.tau * k / sides))
                   for k in range(sides)]
        self.face(list(reversed(rings[0])), corners, material)
        self.face(rings[-1], corners, material)

    def lump(self, center, size, source, material, subdivisions=2):
        """An uneven lump: a ball with its points moved in and out."""
        ball = bmesh.ops.create_icosphere(self.bm, subdivisions=subdivisions, radius=1.0)["verts"]
        turn = Matrix.Rotation(source.uniform(0, 6.28), 3, "Z") @ Matrix.Rotation(source.uniform(0, 6.28), 3, "X")
        for vertex in ball:
            out = 1.0 + source.uniform(-0.3, 0.25)
            vertex.co = turn @ Vector([vertex.co[i] * size[i] * out for i in range(3)]) + Vector(center)
        for face in {face for vertex in ball for face in vertex.link_faces}:
            face.material_index = self.slot(material)
            face.smooth = False
            normal = face.normal
            axis = max(range(3), key=lambda i: abs(normal[i]))
            for loop in face.loops:
                co = loop.vert.co * 7.0
                loop[self.uv].uv = [(co.y, co.z), (co.x, co.z), (co.x, co.y)][axis]

    def finish(self, name):
        self.bm.normal_update()
        mesh = bpy.data.meshes.new(name)
        self.bm.to_mesh(mesh)
        self.bm.free()
        for material in self.materials:
            mesh.materials.append(material)
        # Its middle at its origin: the game turns a chunk around it.
        middle = find_middle(mesh.vertices)
        mesh.transform(Matrix.Translation(-middle))
        item = bpy.data.objects.new(name, mesh)
        item["place"] = middle
        bpy.context.scene.collection.objects.link(item)
        return item


def load_dog():
    """The dog standing as in its file, one mesh without the seams of its texture, and the part of every vertex."""
    bpy.ops.import_scene.gltf(filepath=DOG)
    skin = max((o for o in bpy.data.objects if o.type == "MESH"), key=lambda o: len(o.data.vertices))
    names = {group.index: group.name for group in skin.vertex_groups}

    def part_of(vertex):
        if not vertex.groups:
            return "Chest"
        bone = names[max(vertex.groups, key=lambda g: g.weight).group]
        for part, bones in PARTS.items():
            if any(name in bone for name in bones):
                return part
        return "Chest"

    keys = list(PARTS)
    parts = [keys.index(part_of(vertex)) for vertex in skin.data.vertices]
    bm = bmesh.new()
    bm.from_mesh(skin.data)
    bm.transform(skin.matrix_world)
    layer = bm.verts.layers.int.new("part")
    bm.verts.ensure_lookup_table()
    for vertex, part in zip(bm.verts, parts):
        vertex[layer] = part
    # The seams of the texture split the skin: joined again, only the real edges are open.
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    material = skin.data.materials[0]
    for node in material.node_tree.nodes:
        if node.type == "TEX_IMAGE":
            node.interpolation = "Closest"
    for item in list(bpy.data.objects):
        bpy.data.objects.remove(item)
    return bm, material


def find_loops(edges):
    """The edges sorted into closed rings of vertices."""
    neighbours = {}
    for edge in edges:
        a, b = edge.verts
        neighbours.setdefault(a, []).append(b)
        neighbours.setdefault(b, []).append(a)
    loops = []
    left = set(neighbours)
    while left:
        start = left.pop()
        ring = [start]
        current = start
        while True:
            step = next((v for v in neighbours[current] if v in left), None)
            if step is None:
                break
            ring.append(step)
            left.discard(step)
            current = step
        if len(ring) >= 4:
            loops.append(ring)
    return loops


def cut_part(dog, dog_material, part, materials, source):
    """One part of the dog, its cuts closed with flesh."""
    bm = dog.copy()
    layer = bm.verts.layers.int["part"]
    open_before = {tuple(sorted(tuple(round(c, 5) for c in v.co) for v in edge.verts))
                   for edge in bm.edges if edge.is_boundary}
    wanted = list(PARTS).index(part)
    drop = [face for face in bm.faces
            if max(set(p := [v[layer] for v in face.verts]), key=p.count) != wanted]
    bmesh.ops.delete(bm, geom=drop, context="FACES")
    builder = Builder(bm, [dog_material])
    for face in bm.faces:
        face.material_index = 0
        face.smooth = True

    cut = [edge for edge in bm.edges if edge.is_boundary and
           tuple(sorted(tuple(round(c, 5) for c in v.co) for v in edge.verts)) not in open_before]
    middle = sum((v.co for v in bm.verts), Vector()) / max(1, len(bm.verts))
    for ring in find_loops(cut):
        center = sum((v.co for v in ring), Vector()) / len(ring)
        radius = sum((v.co - center).length for v in ring) / len(ring)
        if radius < 0.008:
            continue
        # Outwards: across the ring, away from the middle of the part.
        across = Vector()
        for index, vertex in enumerate(ring):
            across += (vertex.co - center).cross(ring[(index + 1) % len(ring)].co - center)
        out = across.normalized() if across.length > 1e-9 else (center - middle).normalized()
        if out.dot(center - middle) < 0:
            out = -out
        side = out.orthogonal().normalized()
        other = out.cross(side)

        def uv(co):
            away = co - center
            return 0.5 + away.dot(side) * 6.0, 0.5 + away.dot(other) * 6.0

        inner = [builder.bm.verts.new(center + (v.co - center) * source.uniform(0.5, 0.72) +
                                      out * radius * source.uniform(0.02, 0.3)) for v in ring]
        tip = builder.bm.verts.new(center + out * radius * 0.18)
        for index in range(len(ring)):
            n = (index + 1) % len(ring)
            quad = [ring[index], ring[n], inner[n], inner[index]]
            builder.face(quad, [uv(v.co) for v in quad], materials["flesh"])
            fan = [inner[index], inner[n], tip]
            builder.face(fan, [uv(v.co) for v in fan], materials["flesh"])
        thick = min(0.022, max(0.008, radius * 0.24))
        end = center + out * (radius * 0.35 + source.uniform(0.02, 0.045)) + side * source.uniform(-0.008, 0.008)
        builder.tube([center - out * 0.02, center + (end - center) * 0.7, end], [thick, thick * 0.9, thick * 0.55], 5,
                     materials["bone"])
    bmesh.ops.recalc_face_normals(builder.bm, faces=builder.bm.faces)
    return builder.finish(part)


def make_ribs(materials, source):
    """A piece of the rib cage: the spine, the ribs, some of them broken, and rags of meat between them."""
    builder = Builder()
    for index in range(7):
        y = (index - 3) * 0.05
        builder.lump((0, y, 0), (0.02, 0.021, 0.024), source, materials["bone"], 1)
        builder.tube([Vector((0, y, 0.01)), Vector((0, y - 0.012, 0.05))], [0.009, 0.004], 4, materials["bone"])
    arcs = {}
    for index in range(6):
        y = (index - 2.5) * 0.052
        for sign in (-1, 1):
            reach = source.choice([1.0, 0.95, 0.6, 0.9, 0.45])
            count = max(3, int(8 * reach))
            wide = 0.105 - 0.012 * abs(index - 2)
            points = [Vector((sign * wide * math.sin(2.7 * reach * k / count), y - 0.03 * k / count,
                              -0.12 + 0.12 * math.cos(2.7 * reach * k / count))) for k in range(count + 1)]
            builder.tube(points, [0.0095 - 0.004 * k / count for k in range(count + 1)], 4, materials["bone"])
            arcs[index, sign] = points
    for (index, sign), points in arcs.items():
        beside = arcs.get((index + 1, sign))
        if beside is None or source.random() < 0.25:
            continue
        for k in range(min(len(points), len(beside)) - 1 - source.randint(0, 2)):
            corners = [points[k], beside[k], beside[k + 1], points[k + 1]]
            for inwards in (0.0, 0.004):
                vertices = [builder.bm.verts.new(c * (1.0 - inwards * 8)) for c in corners]
                uvs = [(k / 4, 0), (k / 4, 0.4), ((k + 1) / 4, 0.4), ((k + 1) / 4, 0)]
                if inwards:
                    vertices.reverse()
                    uvs.reverse()
                builder.face(vertices, uvs, materials["flesh"])
    return builder.finish("Ribs")


def make_guts(materials, source):
    """A tangle of guts lying in loops, one end trailing away."""
    builder = Builder()
    points = []
    for index in range(46):
        t = index / 45
        angle = t * 17.0 + 0.4 * math.sin(t * 31.0)
        radius = 0.045 + 0.06 * t + 0.022 * math.sin(t * 27.0 + 1.0)
        points.append(Vector((radius * math.cos(angle) + 0.05 * math.sin(t * 9), radius * 0.8 * math.sin(angle),
                              0.02 + 0.045 * t * (1 - t) * 4 * (0.6 + 0.4 * math.sin(angle * 1.7)))))
    for index in range(9):
        points.append(points[-1] + Vector((0.026, 0.012 * math.sin(index * 1.1), -0.004)))
    radii = [0.0155 + 0.0035 * math.sin(index * 1.9) for index in range(len(points))]
    builder.tube(points, radii, 6, materials["guts"], 9.0)
    builder.lump((0.0, 0.0, 0.015), (0.06, 0.05, 0.022), source, materials["flesh"])
    return builder.finish("Guts")


def make_scrap(name, size, has_bone, materials, source):
    builder = Builder()
    builder.lump((0, 0, 0), size, source, materials["flesh"])
    if has_bone:
        builder.tube([Vector((0, -size[1] * 1.9, 0.004)), Vector((0, 0, 0)), Vector((0.006, size[1] * 1.7, 0.0))],
                     [0.012, 0.009, 0.011], 5, materials["bone"])
    return builder.finish(name)


def make_all():
    """Every part, as objects lying at the origin, by name."""
    dog, dog_material = load_dog()
    materials = make_materials()
    source = random.Random(7)
    middle = find_middle(dog.verts)
    # The chest is not a part of its own: the bare ribs and the guts fly out of it.
    items = {part: cut_part(dog, dog_material, part, materials, source) for part in PARTS if part != "Chest"}
    for item in items.values():
        place = Vector(item["place"]) - middle
        print("place", item.name, [round(value, 3) for value in (place.x, place.z, -place.y)])
    dog.free()
    items["Ribs"] = make_ribs(materials, source)
    items["Guts"] = make_guts(materials, source)
    items["ScrapLarge"] = make_scrap("ScrapLarge", (0.05, 0.065, 0.035), False, materials, source)
    items["ScrapBone"] = make_scrap("ScrapBone", (0.035, 0.05, 0.03), True, materials, source)
    items["ScrapSmall"] = make_scrap("ScrapSmall", (0.028, 0.035, 0.018), False, materials, source)
    return items


def main():
    folder = sys.argv[sys.argv.index("--") + 1]
    os.makedirs(folder, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    for name, item in make_all().items():
        bpy.ops.object.select_all(action="DESELECT")
        item.select_set(True)
        bpy.context.view_layer.objects.active = item
        bpy.ops.export_scene.gltf(filepath=os.path.join(folder, name + ".glb"), use_selection=True, export_yup=True,
                                  export_animations=False)
        print("part", name, len(item.data.polygons), "faces", [round(size, 3) for size in item.dimensions])


if __name__ == "__main__":
    main()
