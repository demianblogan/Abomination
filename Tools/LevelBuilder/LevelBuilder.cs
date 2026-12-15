using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;

// Builds parts of maps from code, where exact measures and many repeating pieces matter more than drawing by hand: the
// shell of the chapel (walls with pointed openings, buttresses, the plinth, a gabled roof with its trusses, grates). The
// pieces go into a layer of TrenchBroom (a func_group entity), which the generator replaces as a whole when it runs again;
// everything else of the map (the world drawn by hand, all entities) is kept as it is. The game reads layers as part of
// the world (World::GatherWorld).
//
// All measures are map units (32 = 1 m), Z up, as in TrenchBroom. Run it with Build.ps1.
//
// Written for the C# compiler built into Windows PowerShell (C# 5): no string interpolation, no tuples.
public static class LevelBuilder
{
    // --- Geometry ------------------------------------------------------------------------------------------------------

    public struct Vec
    {
        public double X, Y, Z;
        public Vec(double x, double y, double z) { X = x; Y = y; Z = z; }
        public static Vec operator +(Vec a, Vec b) { return new Vec(a.X + b.X, a.Y + b.Y, a.Z + b.Z); }
        public static Vec operator -(Vec a, Vec b) { return new Vec(a.X - b.X, a.Y - b.Y, a.Z - b.Z); }
        public static Vec operator *(Vec a, double k) { return new Vec(a.X * k, a.Y * k, a.Z * k); }
        public static Vec operator -(Vec a) { return new Vec(-a.X, -a.Y, -a.Z); }
        public double Dot(Vec b) { return X * b.X + Y * b.Y + Z * b.Z; }
        public Vec Cross(Vec b) { return new Vec(Y * b.Z - Z * b.Y, Z * b.X - X * b.Z, X * b.Y - Y * b.X); }
        public double Length() { return Math.Sqrt(Dot(this)); }
        public Vec Normalized() { double l = Length(); return new Vec(X / l, Y / l, Z / l); }
    }

    // One face of a brush: a plane through Point, facing out along Normal, with its texture, shifted by OffsetU and OffsetV
    // pixels along its axes and scaled by ScaleU and ScaleV (units per pixel; see TextureAxes). A picture such as a door
    // or the face of a headstone is put in place and fitted to its face this way.
    public class Face
    {
        public Vec Point, Normal;
        public string Texture;
        public double OffsetU, OffsetV, ScaleU = 1, ScaleV = 1;

        // The texture is laid on it from above, as on a floor, however steep it is: the ground of hills, whose
        // triangles slope every way, would otherwise have its texture turned differently on every triangle.
        public bool IsProjectedFromAbove;

        // Texture axes of its own, instead of those its normal gives (see TextureAxes): set by Rotated, so a texture
        // turns with the brush it lies on.
        public bool HasOwnAxes;
        public Vec AxisU, AxisV;
    }

    public class Brush
    {
        public List<Face> Faces = new List<Face>();
    }

    // Chooses the texture of a face by its outward normal (a unit vector).
    public delegate string TextureChooser(Vec normal);

    public static TextureChooser All(string texture) { return n => texture; }

    // An axis-aligned box.
    public static Brush Box(double x0, double y0, double z0, double x1, double y1, double z1, TextureChooser texture)
    {
        Brush brush = new Brush();
        Vec low = new Vec(Math.Min(x0, x1), Math.Min(y0, y1), Math.Min(z0, z1));
        Vec high = new Vec(Math.Max(x0, x1), Math.Max(y0, y1), Math.Max(z0, z1));
        Vec[] normals = { new Vec(-1, 0, 0), new Vec(1, 0, 0), new Vec(0, -1, 0), new Vec(0, 1, 0), new Vec(0, 0, -1), new Vec(0, 0, 1) };
        foreach (Vec n in normals)
        {
            Vec point = new Vec(n.X < 0 ? low.X : high.X, n.Y < 0 ? low.Y : high.Y, n.Z < 0 ? low.Z : high.Z);
            brush.Faces.Add(new Face { Point = point, Normal = n, Texture = texture(n) });
        }
        return brush;
    }

    // A prism: a convex polygon in the plane of two axes, pushed along the third from depth0 to depth1. axis is the axis it
    // is pushed along ('x', 'y' or 'z'); the polygon gives (a, b) pairs in the other two axes in the order (y, z) for 'x',
    // (x, z) for 'y', (x, y) for 'z'. The order of its corners does not matter: every edge faces away from the middle.
    public static Brush Prism(char axis, double[] polygon, double depth0, double depth1, TextureChooser texture)
    {
        Func<double, double, double, Vec> place = (a, b, d) =>
            axis == 'x' ? new Vec(d, a, b) : axis == 'y' ? new Vec(a, d, b) : new Vec(a, b, d);
        int count = polygon.Length / 2;
        double ma = 0, mb = 0;
        for (int i = 0; i < count; i++) { ma += polygon[i * 2] / count; mb += polygon[i * 2 + 1] / count; }

        Brush brush = new Brush();
        for (int i = 0; i < count; i++)
        {
            int j = (i + 1) % count;
            double ea = polygon[j * 2] - polygon[i * 2], eb = polygon[j * 2 + 1] - polygon[i * 2 + 1];
            // The normal of the edge in the plane: perpendicular to it, turned away from the middle.
            double na = eb, nb = -ea;
            if ((polygon[i * 2] - ma) * na + (polygon[i * 2 + 1] - mb) * nb < 0) { na = -na; nb = -nb; }
            Vec n = (place(na, nb, 0)).Normalized();
            Vec point = place(polygon[i * 2], polygon[i * 2 + 1], depth0);
            brush.Faces.Add(new Face { Point = point, Normal = n, Texture = texture(n) });
        }
        Vec back = place(0, 0, -1), front = place(0, 0, 1);
        brush.Faces.Add(new Face { Point = place(ma, mb, Math.Min(depth0, depth1)), Normal = back, Texture = texture(back) });
        brush.Faces.Add(new Face { Point = place(ma, mb, Math.Max(depth0, depth1)), Normal = front, Texture = texture(front) });
        return brush;
    }

    // A column under a triangle: the triangle a, b, c (in any order) as its top, walls straight down from its edges and a
    // flat bottom at bottom. The top has topTexture, laid on from above (see Face.IsProjectedFromAbove), so it runs on
    // from one column to the next; the walls and the bottom have sideTexture. The ground of the town is made of them
    // (see Terrain.cs), and the streets lying on it.
    public static Brush TriangleColumn(Vec a, Vec b, Vec c, double bottom, string topTexture, string sideTexture)
    {
        Brush brush = new Brush();
        Vec middle = (a + b + c) * (1.0 / 3);

        Vec up = (b - a).Cross(c - a).Normalized();
        if (up.Z < 0) up = -up;
        brush.Faces.Add(new Face { Point = a, Normal = up, Texture = topTexture, IsProjectedFromAbove = true });

        Vec[] corners = { a, b, c };
        for (int k = 0; k < 3; k++)
        {
            Vec p = corners[k], q = corners[(k + 1) % 3];
            // Level and at right angles to the edge, turned away from the middle of the triangle.
            Vec side = new Vec(q.Y - p.Y, p.X - q.X, 0).Normalized();
            if (side.Dot(middle - p) > 0) side = -side;
            brush.Faces.Add(new Face { Point = p, Normal = side, Texture = sideTexture });
        }

        brush.Faces.Add(new Face { Point = new Vec(a.X, a.Y, bottom), Normal = new Vec(0, 0, -1), Texture = sideTexture });
        return brush;
    }

    // A pyramid: a base rectangle x0..x1, y0..y1 at height zBase, and four sloped sides meeting in a point at apexZ above
    // its middle (a spire). The normal of a side is perpendicular to its base edge and to the line from that edge up to
    // the apex: for the west side the line goes (middleX - x0) east and (apexZ - zBase) up, so the normal points
    // (-(apexZ - zBase), 0, middleX - x0): west and up.
    public static Brush Pyramid(double x0, double y0, double x1, double y1, double zBase, double apexZ, TextureChooser texture)
    {
        double middleX = (x0 + x1) / 2, middleY = (y0 + y1) / 2, rise = apexZ - zBase;
        Vec[] points = { new Vec(x0, middleY, zBase), new Vec(x1, middleY, zBase), new Vec(middleX, y0, zBase),
                         new Vec(middleX, y1, zBase), new Vec(middleX, middleY, zBase) };
        Vec[] normals = { new Vec(-rise, 0, middleX - x0), new Vec(rise, 0, x1 - middleX), new Vec(0, -rise, middleY - y0),
                          new Vec(0, rise, y1 - middleY), new Vec(0, 0, -1) };
        Brush brush = new Brush();
        for (int i = 0; i < points.Length; i++)
        {
            Vec n = normals[i].Normalized();
            brush.Faces.Add(new Face { Point = points[i], Normal = n, Texture = texture(n) });
        }
        return brush;
    }

    // A frustum: a convex polygon of (x, y) pairs at height z0, and the same polygon shrunk towards its middle by topScale
    // and moved by (topDx, topDy) at height z1, with sloped sides between them (a tier of a haystack, a mound of rubble).
    // Each side is a flat trapezoid: its bottom edge and its top edge are parallel, because the top polygon is a shrunk
    // copy of the bottom one. The normal of a side is the cross product of its bottom edge and its edge going up, turned
    // away from the middle of the frustum. The corners must make a convex polygon, given round in either direction.
    public static Brush Frustum(double[] polygon, double z0, double z1, double topScale, double topDx, double topDy,
                                TextureChooser texture)
    {
        int count = polygon.Length / 2;
        double mx = 0, my = 0;
        for (int i = 0; i < count; i++) { mx += polygon[i * 2] / count; my += polygon[i * 2 + 1] / count; }
        Func<int, Vec> bottom = i => new Vec(polygon[i * 2], polygon[i * 2 + 1], z0);
        Func<int, Vec> top = i => new Vec(mx + (polygon[i * 2] - mx) * topScale + topDx,
                                          my + (polygon[i * 2 + 1] - my) * topScale + topDy, z1);
        // The middle of the solid, halfway up between the middles of the two polygons.
        Vec middle = new Vec(mx + topDx / 2, my + topDy / 2, (z0 + z1) / 2);

        Brush brush = new Brush();
        int turn = 0;
        for (int i = 0; i < count; i++)
        {
            int j = (i + 1) % count, k = (i + 2) % count;
            Vec a = bottom(i), b = bottom(j);
            // A convex polygon turns the same way at every corner: the z of the cross product of two edges keeps its sign.
            int sign = Math.Sign((b - a).Cross(bottom(k) - b).Z);
            if (sign != 0 && turn != 0 && sign != turn)
                throw new ArgumentException("The polygon of a frustum is not convex.");
            if (sign != 0) turn = sign;

            Vec n = (b - a).Cross(top(i) - a).Normalized();
            if (n.Dot(a - middle) < 0) n = -n;
            brush.Faces.Add(new Face { Point = a, Normal = n, Texture = texture(n) });
        }
        Vec down = new Vec(0, 0, -1), up = new Vec(0, 0, 1);
        brush.Faces.Add(new Face { Point = new Vec(mx, my, z0), Normal = down, Texture = texture(down) });
        brush.Faces.Add(new Face { Point = top(0), Normal = up, Texture = texture(up) });
        return brush;
    }

    // A beam of square section between two points in the plane of two axes (see Prism), thickness wide across it.
    public static Brush Beam(char axis, double a0, double b0, double a1, double b1, double thickness, double depth0, double depth1,
                             TextureChooser texture)
    {
        double ea = a1 - a0, eb = b1 - b0, length = Math.Sqrt(ea * ea + eb * eb);
        double na = -eb / length * thickness / 2, nb = ea / length * thickness / 2;
        return Prism(axis, new double[] { a0 + na, b0 + nb, a1 + na, b1 + nb, a1 - na, b1 - nb, a0 - na, b0 - nb },
                     depth0, depth1, texture);
    }

    // Turns a brush by quarter turns about z (one takes (x, y) to (-y, x): east to north) and then moves it by (dx, dy):
    // the points and the normals of its faces. The texture axes follow from the normals when the map is written (see
    // TextureAxes), so a brush built in its own frame (a grave facing east, a house facing east) can face any side.
    public static Brush Turned(Brush brush, int quarterTurns, double dx, double dy)
    {
        foreach (Face face in brush.Faces)
        {
            for (int k = 0; k < ((quarterTurns % 4) + 4) % 4; k++)
            {
                face.Point = new Vec(-face.Point.Y, face.Point.X, face.Point.Z);
                face.Normal = new Vec(-face.Normal.Y, face.Normal.X, face.Normal.Z);
            }
            face.Point = face.Point + new Vec(dx, dy, 0);
        }
        return brush;
    }

    // Turns a brush by angle degrees about z (counter-clockwise seen from above: east towards north) and then moves it by
    // (dx, dy, dz). Unlike Turned, the angle is any, so a house can stand along a crooked street. The texture turns and
    // moves with the brush: every face keeps the axes it had (its own, or those of its normal before the turn, turned
    // with it), and its offsets are corrected for the move. On a face a pixel is at
    //   s = (U . p) / scaleU + offsetU;
    // after the turn R and the move t the point is R p + t and the axis R U, and (R U) . (R p + t) = U . p + (R U) . t, so
    // the offset loses (R U) . t / scaleU and s stays the same at the same place of the brush.
    public static Brush Rotated(Brush brush, double angle, double dx, double dy, double dz)
    {
        double radians = angle * Math.PI / 180, cos = Math.Cos(radians), sin = Math.Sin(radians);
        Func<Vec, Vec> turn = p => new Vec(p.X * cos - p.Y * sin, p.X * sin + p.Y * cos, p.Z);
        Vec move = new Vec(dx, dy, dz);
        foreach (Face face in brush.Faces)
        {
            if (!face.HasOwnAxes && !face.IsProjectedFromAbove)
            {
                TextureAxes(face.Normal.Normalized(), out face.AxisU, out face.AxisV);
                face.HasOwnAxes = true;
            }
            face.Point = turn(face.Point) + move;
            face.Normal = turn(face.Normal);
            if (face.HasOwnAxes)
            {
                face.AxisU = turn(face.AxisU);
                face.AxisV = turn(face.AxisV);
                face.OffsetU -= face.AxisU.Dot(move) / face.ScaleU;
                face.OffsetV -= face.AxisV.Dot(move) / face.ScaleV;
            }
        }
        return brush;
    }

    // --- Writing --------------------------------------------------------------------------------------------------------

    static string Number(double value)
    {
        double rounded = Math.Round(value, 4);
        if (Math.Abs(rounded - Math.Round(rounded)) < 1e-9) rounded = Math.Round(rounded);
        return rounded.ToString("0.####", CultureInfo.InvariantCulture);
    }

    static string Point(Vec p) { return "( " + Number(p.X) + " " + Number(p.Y) + " " + Number(p.Z) + " )"; }

    // The texture axes of a face (Valve 220): U across, V down the texture. Walls and floors get the axes TrenchBroom gives
    // them; a sloped face (the roof) gets U along its level edge and V down its slope, so rows of shingles lie level.
    static void TextureAxes(Vec n, out Vec u, out Vec v)
    {
        double ax = Math.Abs(n.X), ay = Math.Abs(n.Y), az = Math.Abs(n.Z);
        if (az > 0.999) { u = new Vec(1, 0, 0); v = new Vec(0, -1, 0); return; }
        if (az < 0.001)
        {
            if (ax >= ay) { u = new Vec(0, 1, 0); v = new Vec(0, 0, -1); }
            else { u = new Vec(1, 0, 0); v = new Vec(0, 0, -1); }
            return;
        }
        u = new Vec(0, 0, 1).Cross(n).Normalized();
        v = n.Cross(u).Normalized();
        if (v.Z > 0) v = -v;
    }

    static string FaceLine(Face face)
    {
        // Three points on the plane, in the order whose cross product faces out (see World::MapFace): with p1 on the
        // plane, p0 = p1 + a and p2 = p1 + b, cross(a, b) must be the normal: a any direction in the plane, b = n x a.
        Vec n = face.Normal.Normalized();
        Vec helper = Math.Abs(n.Z) < 0.9 ? new Vec(0, 0, 1) : new Vec(1, 0, 0);
        Vec a = helper.Cross(n).Normalized() * 64;
        Vec b = n.Cross(a);
        Vec p1 = face.Point, p0 = p1 + a, p2 = p1 + b;
        Vec u, v;
        if (face.HasOwnAxes) { u = face.AxisU; v = face.AxisV; }
        else TextureAxes(face.IsProjectedFromAbove ? new Vec(0, 0, 1) : n, out u, out v);
        return Point(p0) + " " + Point(p1) + " " + Point(p2) + " " + face.Texture + " [ " + Number(u.X) + " " + Number(u.Y) + " " +
               Number(u.Z) + " " + Number(face.OffsetU) + " ] [ " + Number(v.X) + " " + Number(v.Y) + " " + Number(v.Z) + " " +
               Number(face.OffsetV) + " ] 0 " + Number(face.ScaleU) + " " + Number(face.ScaleV);
    }

    static string BrushText(Brush brush, int index)
    {
        StringBuilder text = new StringBuilder();
        text.Append("// brush " + index + "\n{\n");
        foreach (Face face in brush.Faces) text.Append(FaceLine(face) + "\n");
        text.Append("}\n");
        return text.ToString();
    }

    // --- The map file ---------------------------------------------------------------------------------------------------

    // An entity of the map as text: its comment line, its lines, and where its brushes start.
    class EntityText
    {
        public List<string> Lines = new List<string>();
        public string Property(string key)
        {
            string prefix = "\"" + key + "\" \"";
            foreach (string line in Lines)
                if (line.StartsWith(prefix)) return line.Substring(prefix.Length, line.Length - prefix.Length - 1);
            return null;
        }
    }

    // Splits the text of a map into its header (comments before the first entity) and entities, by the braces at the top
    // level. Brushes are kept as lines inside their entity.
    static List<EntityText> ReadEntities(string[] lines, List<string> header)
    {
        List<EntityText> entities = new List<EntityText>();
        EntityText current = null;
        int depth = 0;
        foreach (string raw in lines)
        {
            string line = raw.TrimEnd('\r');
            if (depth == 0 && line.StartsWith("{")) { current = new EntityText(); entities.Add(current); }
            if (current == null) { if (!line.StartsWith("// entity")) header.Add(line); continue; }
            if (depth == 0 && line.StartsWith("// entity")) continue;
            if (line.StartsWith("{")) depth++;
            if (line.StartsWith("}")) depth--;
            if (depth > 0 || line.StartsWith("}")) current.Lines.Add(line);
            if (depth == 0) current = null;
        }
        return entities;
    }

    // The brushes of an entity: for every brush, its lines (from "{" to "}"), with the bounds of the points of its faces.
    class BrushText2
    {
        public List<string> Lines = new List<string>();
        public double MinX = 1e9, MinY = 1e9, MinZ = 1e9, MaxX = -1e9, MaxY = -1e9, MaxZ = -1e9;
        public HashSet<string> Textures = new HashSet<string>();
    }

    static List<BrushText2> SplitBrushes(EntityText entity, List<string> otherLines)
    {
        List<BrushText2> brushes = new List<BrushText2>();
        BrushText2 current = null;
        for (int i = 1; i < entity.Lines.Count - 1; i++)
        {
            string line = entity.Lines[i];
            if (line.StartsWith("// brush")) continue;
            if (line.StartsWith("{")) { current = new BrushText2(); brushes.Add(current); }
            if (current == null) { otherLines.Add(line); continue; }
            current.Lines.Add(line);
            if (line.StartsWith("("))
            {
                string[] parts = line.Split(' ');
                for (int k = 0; k < 3; k++)
                {
                    double x = double.Parse(parts[1 + k * 5], CultureInfo.InvariantCulture);
                    double y = double.Parse(parts[2 + k * 5], CultureInfo.InvariantCulture);
                    double z = double.Parse(parts[3 + k * 5], CultureInfo.InvariantCulture);
                    current.MinX = Math.Min(current.MinX, x); current.MaxX = Math.Max(current.MaxX, x);
                    current.MinY = Math.Min(current.MinY, y); current.MaxY = Math.Max(current.MaxY, y);
                    current.MinZ = Math.Min(current.MinZ, z); current.MaxZ = Math.Max(current.MaxZ, z);
                }
                current.Textures.Add(parts[15]);
            }
            if (line.StartsWith("}")) current = null;
        }
        return brushes;
    }

    // Writes the map again: its header, every entity, and the layer layerName holding layerBrushes and pointEntities (all
    // replaced if the map has the layer, added otherwise; a point entity belongs to a layer by its _tb_layer property).
    // removeFromWorld picks brushes of the world drawn by hand that the layer replaces, and removeEntity point entities placed
    // by hand (in no layer) it replaces (both once: later runs find none). Returns how many brushes and entities were removed.
    // layerProperties are set on the layer itself (such as "_lightmap_scale", see World::MapBrush::lightmapScale),
    // worldProperties on the world (such as "_navmesh_bounds", see World::BuildNavMeshGeometry). brushEntities are
    // entities of their own made of brushes, in the layer like the point entities (such as func_water: not part of the
    // world, so neither solid nor lit by the bake).
    public static int WriteLayer(string mapPath, string layerName, List<Brush> layerBrushes,
                                 Func<double, double, double, double, double, double, HashSet<string>, bool> removeFromWorld,
                                 List<Dictionary<string, string>> pointEntities, Func<string, bool> removeEntity,
                                 Dictionary<string, string> layerProperties = null,
                                 Dictionary<string, string> worldProperties = null,
                                 List<BrushEntity> brushEntities = null)
    {
        if (layerProperties == null) layerProperties = new Dictionary<string, string>();
        if (worldProperties == null) worldProperties = new Dictionary<string, string>();
        List<string> header = new List<string>();
        List<EntityText> entities = ReadEntities(File.ReadAllLines(mapPath), header);
        StringBuilder text = new StringBuilder();
        foreach (string line in header) text.Append(line + "\n");

        // The id of the layer: its own if the map has it, otherwise the next free one.
        int largestLayerId = 0;
        string layerId = null;
        foreach (EntityText entity in entities)
        {
            int id;
            if (entity.Property("_tb_id") != null && int.TryParse(entity.Property("_tb_id"), out id))
                largestLayerId = Math.Max(largestLayerId, id);
            if (entity.Property("classname") == "func_group" && entity.Property("_tb_name") == layerName)
                layerId = entity.Property("_tb_id");
        }
        bool hasLayer = layerId != null;
        if (!hasLayer) layerId = (largestLayerId + 1).ToString();

        int removed = 0, index = 0;
        foreach (EntityText entity in entities)
        {
            string className = entity.Property("classname");
            bool isWorld = className == "worldspawn";
            bool isLayer = className == "func_group" && entity.Property("_tb_name") == layerName;

            // The point entities of the layer are written anew below; those it replaces are left out.
            if (entity.Property("_tb_layer") == layerId) continue;
            bool byHand = !isWorld && !isLayer && className != null && entity.Property("_tb_layer") == null;
            if (byHand && removeEntity != null && removeEntity(className)) { removed++; continue; }

            text.Append("// entity " + index++ + "\n");
            if (!isWorld && !isLayer) { foreach (string line in entity.Lines) text.Append(line + "\n"); continue; }

            List<string> properties = new List<string>();
            List<BrushText2> brushes = SplitBrushes(entity, properties);
            text.Append("{\n");
            // A property of the layer or the world given anew replaces the one it had.
            Dictionary<string, string> given = isLayer ? layerProperties : worldProperties;
            foreach (string line in properties)
            {
                bool isReplaced = false;
                foreach (string key in given.Keys) isReplaced |= line.StartsWith("\"" + key + "\" ");
                if (!isReplaced) text.Append(line + "\n");
            }
            foreach (KeyValuePair<string, string> property in given)
                text.Append("\"" + property.Key + "\" \"" + property.Value + "\"\n");
            int brushIndex = 0;
            if (isWorld)
            {
                foreach (BrushText2 brush in brushes)
                {
                    if (removeFromWorld != null &&
                        removeFromWorld(brush.MinX, brush.MaxX, brush.MinY, brush.MaxY, brush.MinZ, brush.MaxZ, brush.Textures))
                    {
                        removed++;
                        continue;
                    }
                    text.Append("// brush " + brushIndex++ + "\n");
                    foreach (string line in brush.Lines) text.Append(line + "\n");
                }
            }
            else
            {
                foreach (Brush brush in layerBrushes) text.Append(BrushText(brush, brushIndex++));
            }
            text.Append("}\n");
        }

        if (!hasLayer)
        {
            text.Append("// entity " + index++ + "\n{\n\"classname\" \"func_group\"\n\"_tb_type\" \"_tb_layer\"\n");
            text.Append("\"_tb_name\" \"" + layerName + "\"\n\"_tb_id\" \"" + layerId + "\"\n");
            text.Append("\"_tb_layer_sort_index\" \"" + largestLayerId + "\"\n");
            foreach (KeyValuePair<string, string> property in layerProperties)
                text.Append("\"" + property.Key + "\" \"" + property.Value + "\"\n");
            int brushIndex = 0;
            foreach (Brush brush in layerBrushes) text.Append(BrushText(brush, brushIndex++));
            text.Append("}\n");
        }

        if (pointEntities != null)
        {
            foreach (Dictionary<string, string> properties in pointEntities)
            {
                text.Append("// entity " + index++ + "\n{\n");
                foreach (KeyValuePair<string, string> property in properties)
                    text.Append("\"" + property.Key + "\" \"" + property.Value + "\"\n");
                text.Append("\"_tb_layer\" \"" + layerId + "\"\n}\n");
            }
        }

        if (brushEntities != null)
        {
            foreach (BrushEntity entity in brushEntities)
            {
                text.Append("// entity " + index++ + "\n{\n");
                foreach (KeyValuePair<string, string> property in entity.Properties)
                    text.Append("\"" + property.Key + "\" \"" + property.Value + "\"\n");
                text.Append("\"_tb_layer\" \"" + layerId + "\"\n");
                int brushIndex = 0;
                foreach (Brush brush in entity.Brushes) text.Append(BrushText(brush, brushIndex++));
                text.Append("}\n");
            }
        }

        // Another program (the antivirus, reading the map just written) may hold the file for a moment: tried again a few
        // times, half a second apart, before giving up.
        string mapText = text.ToString().Replace("\n", "\r\n");
        for (int attempt = 1; ; attempt++)
        {
            try
            {
                File.WriteAllText(mapPath, mapText, new UTF8Encoding(false));
                break;
            }
            catch (IOException)
            {
                // C# 5 of Windows PowerShell has no exception filters: the last failure is thrown on by hand.
                if (attempt >= 10)
                    throw;
                System.Threading.Thread.Sleep(500);
            }
        }
        return removed;
    }

    // An entity made of brushes (see WriteLayer): its properties (its class first) and its brushes.
    public class BrushEntity
    {
        public Dictionary<string, string> Properties = new Dictionary<string, string>();
        public List<Brush> Brushes = new List<Brush>();
    }

    // The properties of a point entity, in the order they are written: its class, its origin, then the rest in pairs.
    public static Dictionary<string, string> Entity(string className, double x, double y, double z, params string[] properties)
    {
        Dictionary<string, string> entity = new Dictionary<string, string>();
        entity["classname"] = className;
        entity["origin"] = Number(x) + " " + Number(y) + " " + Number(z);
        for (int i = 0; i + 1 < properties.Length; i += 2) entity[properties[i]] = properties[i + 1];
        return entity;
    }
}
