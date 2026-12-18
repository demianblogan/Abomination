using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;

// Makes the scene of the main menu from a level: a copy of the map with only what the still camera of the menu sees, so
// the menu costs the video card (and the bake) a small part of the level. A brush stays when rays find it seen, or
// throwing a shadow or hiding the sky of what is seen (see Visibility.cs); a point entity when it is in the view of the
// camera, or may throw the shadow of the sun into it; everything else goes (the town behind
// the camera, the inside of the chapel, the monsters). The layers of TrenchBroom stay, maybe empty, so the copy opens
// there like the level. The player start becomes the camera: the menu shows the view of the player standing there.
//
// All measures are map units (32 = 1 m), Z up, as in TrenchBroom. Run it with Build.ps1 after the level changes.
//
// Written for the C# compiler built into Windows PowerShell (C# 5): no string interpolation, no tuples.
public static partial class MenuScene
{
    // --- The camera -----------------------------------------------------------------------------------------------------

    // Where the camera of the menu stands: the origin of the player start (copied with F3 in the game), the facing (yaw,
    // degrees from +X towards +Y, like "angle" in TrenchBroom) and how far it looks up (degrees).
    static readonly double[] CameraOrigin = { 756, -652, -62 };
    const double CameraYaw = 126;
    const double CameraPitch = 24;

    // The eyes are this far above the origin of the player start: the center of the box 4 units above it (see
    // World/PlayerStart.h), the eyes 18 above the center (Gameplay::PlayerEyeHeight).
    const double EyesAboveOrigin = 22;

    // The view of the game: 60 degrees from top to bottom (Renderer::CameraLens), as wide as a 21:9 screen at the most,
    // with a margin, so a wider window or a sway of the numbers never shows a hole at the edge.
    const double VerticalFieldOfView = 60;
    const double WidestAspectRatio = 2.4;
    const double MarginDegrees = 6;

    // How far a brush or a model may throw a shadow into the view: things up to some 45 m high, with the sun 30 degrees
    // above the horizon (1 / tan 30 = 1.7 times as long as they are high).
    const double ShadowLength = 2560;

    // A point entity counts as a box of this half size around its origin (a tree is the biggest of them); a light as a
    // much bigger one, so a lamp just out of the view still lights what is in it.
    const double ModelHalfSize = 192;
    const double LightHalfSize = 640;

    // --- Geometry -------------------------------------------------------------------------------------------------------

    struct Vec
    {
        public double X, Y, Z;
        public Vec(double x, double y, double z) { X = x; Y = y; Z = z; }
        public static Vec operator +(Vec a, Vec b) { return new Vec(a.X + b.X, a.Y + b.Y, a.Z + b.Z); }
        public static Vec operator -(Vec a, Vec b) { return new Vec(a.X - b.X, a.Y - b.Y, a.Z - b.Z); }
        public static Vec operator *(Vec a, double k) { return new Vec(a.X * k, a.Y * k, a.Z * k); }
        public double Dot(Vec b) { return X * b.X + Y * b.Y + Z * b.Z; }
        public Vec Cross(Vec b) { return new Vec(Y * b.Z - Z * b.Y, Z * b.X - X * b.Z, X * b.Y - Y * b.X); }
        public Vec Normalized() { double l = Math.Sqrt(Dot(this)); return new Vec(X / l, Y / l, Z / l); }
    }

    // A plane: the points p with Normal.Dot(p) == Distance; Normal points out of the brush (or out of the view).
    struct Plane
    {
        public Vec Normal;
        public double Distance;
    }

    // An axis-aligned box.
    struct Box
    {
        public Vec Min, Max;
    }

    static Vec Direction(double yawDegrees, double pitchDegrees)
    {
        double yaw = yawDegrees * Math.PI / 180, pitch = pitchDegrees * Math.PI / 180;
        return new Vec(Math.Cos(pitch) * Math.Cos(yaw), Math.Cos(pitch) * Math.Sin(yaw), Math.Sin(pitch));
    }

    // The planes of the view, facing out of it: left, right, bottom, top, and one just behind the eyes. A point is in the
    // view when it is behind (inside) all five. There is no far plane: the view reaches the horizon.
    static List<Plane> MakeView(Vec eyes, Vec forward)
    {
        Vec right = forward.Cross(new Vec(0, 0, 1)).Normalized();
        Vec up = right.Cross(forward);

        double halfVertical = (VerticalFieldOfView / 2 + MarginDegrees) * Math.PI / 180;
        double halfHorizontal = Math.Atan(Math.Tan(VerticalFieldOfView / 2 * Math.PI / 180) * WidestAspectRatio) +
                                MarginDegrees * Math.PI / 180;

        // A side plane through the eyes, turned halfAngle from the forward direction towards side: its normal is the side
        // turned back by the same angle, so the edge of the view, forward * cos + side * sin, lies in it.
        var planes = new List<Plane>();
        foreach (var side in new[] { right * -1, right })
            planes.Add(PlaneThrough(eyes, side * Math.Cos(halfHorizontal) - forward * Math.Sin(halfHorizontal)));
        foreach (var side in new[] { up * -1, up })
            planes.Add(PlaneThrough(eyes, side * Math.Cos(halfVertical) - forward * Math.Sin(halfVertical)));

        // Behind the eyes, with a few meters of margin: the ground under the feet is seen at the bottom of the view.
        planes.Add(PlaneThrough(eyes - forward * 128, forward * -1));
        return planes;
    }

    static Plane PlaneThrough(Vec point, Vec normal)
    {
        return new Plane { Normal = normal, Distance = normal.Dot(point) };
    }

    // Whether a box, or its shadow (the box moved away from the sun by any length up to ShadowLength), may reach into the
    // view. For each plane of the view the corner of the box deepest inside it is found; the box is wholly outside when
    // that corner is outside. Moving the box by -towardsSun * t lowers its distance to the plane by t * (towardsSun . n);
    // the deepest of those moves is the full ShadowLength when that number is positive, none otherwise. Keeping a box
    // that is inside every plane on its own may keep a few too many near the corners of the view, never too few.
    static bool MayBeSeen(Box box, List<Plane> view, Vec towardsSun)
    {
        foreach (Plane plane in view)
        {
            Vec n = plane.Normal;
            Vec deepest = new Vec(n.X > 0 ? box.Min.X : box.Max.X, n.Y > 0 ? box.Min.Y : box.Max.Y,
                                  n.Z > 0 ? box.Min.Z : box.Max.Z);
            double outside = n.Dot(deepest) - plane.Distance;
            double shadowReach = ShadowLength * Math.Max(0, towardsSun.Dot(n));
            if (outside - shadowReach > 0)
                return false;
        }
        return true;
    }

    // The planes of a brush from its faces, "( x y z ) ( x y z ) ( x y z ) texture ...". The normal of three points p0, p1,
    // p2 written by TrenchBroom is (p2 - p0) x (p1 - p0), pointing out of the brush, like in Quake.
    static List<Plane> ReadBrushPlanes(List<string> faceLines)
    {
        var planes = new List<Plane>();
        foreach (string line in faceLines)
        {
            string[] parts = line.Split(new[] { '(', ')' }, StringSplitOptions.RemoveEmptyEntries);
            var points = new Vec[3];
            for (int i = 0; i < 3; ++i)
            {
                string[] numbers = parts[i * 2].Trim().Split(' ');
                points[i] = new Vec(Parse(numbers[0]), Parse(numbers[1]), Parse(numbers[2]));
            }
            Vec normal = (points[2] - points[0]).Cross(points[1] - points[0]).Normalized();
            planes.Add(new Plane { Normal = normal, Distance = normal.Dot(points[0]) });
        }
        return planes;
    }

    // The box around the corners of a brush. A corner is where three planes meet and no other plane has it outside.
    // Returns false for a brush with no corners (its planes facing the wrong way).
    static bool FindBrushBox(List<Plane> planes, out Box box)
    {
        box = new Box { Min = new Vec(double.MaxValue, double.MaxValue, double.MaxValue),
                        Max = new Vec(double.MinValue, double.MinValue, double.MinValue) };
        bool hasCorner = false;
        for (int a = 0; a < planes.Count; ++a)
            for (int b = a + 1; b < planes.Count; ++b)
                for (int c = b + 1; c < planes.Count; ++c)
                {
                    Vec corner;
                    if (!Intersect(planes[a], planes[b], planes[c], out corner))
                        continue;
                    bool isInside = true;
                    foreach (Plane plane in planes)
                        if (plane.Normal.Dot(corner) - plane.Distance > 0.01)
                        {
                            isInside = false;
                            break;
                        }
                    if (!isInside)
                        continue;
                    hasCorner = true;
                    box.Min = new Vec(Math.Min(box.Min.X, corner.X), Math.Min(box.Min.Y, corner.Y),
                                      Math.Min(box.Min.Z, corner.Z));
                    box.Max = new Vec(Math.Max(box.Max.X, corner.X), Math.Max(box.Max.Y, corner.Y),
                                      Math.Max(box.Max.Z, corner.Z));
                }
        return hasCorner;
    }

    // The point where three planes meet (Cramer's rule in vector form):
    //   p = (d1 (n2 x n3) + d2 (n3 x n1) + d3 (n1 x n2)) / (n1 . (n2 x n3)).
    // False when two of them are parallel (the denominator is about 0).
    static bool Intersect(Plane p1, Plane p2, Plane p3, out Vec point)
    {
        Vec n23 = p2.Normal.Cross(p3.Normal);
        double denominator = p1.Normal.Dot(n23);
        point = new Vec(0, 0, 0);
        if (Math.Abs(denominator) < 1e-9)
            return false;
        point = (n23 * p1.Distance + p3.Normal.Cross(p1.Normal) * p2.Distance + p1.Normal.Cross(p2.Normal) * p3.Distance) *
                (1 / denominator);
        return true;
    }

    static double Parse(string text)
    {
        return double.Parse(text, CultureInfo.InvariantCulture);
    }

    // --- The map --------------------------------------------------------------------------------------------------------

    // One entity of the map: its "key" "value" lines and its brushes (each the lines of its faces).
    class Entity
    {
        public List<string> PropertyLines = new List<string>();
        public List<List<string>> Brushes = new List<List<string>>();

        public string Get(string key)
        {
            string prefix = "\"" + key + "\" \"";
            foreach (string line in PropertyLines)
                if (line.StartsWith(prefix))
                    return line.Substring(prefix.Length, line.Length - prefix.Length - 1);
            return null;
        }

        public void Set(string key, string value)
        {
            string prefix = "\"" + key + "\" \"";
            string newLine = prefix + value + "\"";
            for (int i = 0; i < PropertyLines.Count; ++i)
                if (PropertyLines[i].StartsWith(prefix))
                {
                    PropertyLines[i] = newLine;
                    return;
                }
            PropertyLines.Add(newLine);
        }
    }

    static List<Entity> ReadMap(string path, List<string> headerLines)
    {
        var entities = new List<Entity>();
        Entity entity = null;
        List<string> brush = null;
        bool isHeader = true;
        foreach (string rawLine in File.ReadAllLines(path))
        {
            string line = rawLine.Trim();
            if (line.StartsWith("// entity"))
                isHeader = false;
            if (line.StartsWith("//"))
            {
                // The comments of TrenchBroom at the top (game, format) are kept; "// entity 3", "// brush 7" are not.
                if (isHeader)
                    headerLines.Add(line);
                continue;
            }
            isHeader = false;
            if (line == "{")
            {
                if (entity == null)
                    entity = new Entity();
                else
                    brush = new List<string>();
            }
            else if (line == "}")
            {
                if (brush != null)
                {
                    entity.Brushes.Add(brush);
                    brush = null;
                }
                else
                {
                    entities.Add(entity);
                    entity = null;
                }
            }
            else if (line.Length > 0)
            {
                if (brush != null)
                    brush.Add(line);
                else
                    entity.PropertyLines.Add(line);
            }
        }
        return entities;
    }

    static void WriteMap(string path, List<string> headerLines, List<Entity> entities, string sourceName)
    {
        var text = new StringBuilder();
        foreach (string line in headerLines)
            text.Append(line).Append("\r\n");
        text.Append("// The scene of the main menu, made from " + sourceName +
                    " by Tools/MenuScene: run it again rather than edit.\r\n");
        for (int e = 0; e < entities.Count; ++e)
        {
            text.Append("// entity ").Append(e).Append("\r\n{\r\n");
            foreach (string line in entities[e].PropertyLines)
                text.Append(line).Append("\r\n");
            for (int b = 0; b < entities[e].Brushes.Count; ++b)
            {
                text.Append("// brush ").Append(b).Append("\r\n{\r\n");
                foreach (string line in entities[e].Brushes[b])
                    text.Append(line).Append("\r\n");
                text.Append("}\r\n");
            }
            text.Append("}\r\n");
        }
        File.WriteAllText(path, text.ToString(), new UTF8Encoding(false));
    }

    // --- Run ------------------------------------------------------------------------------------------------------------

    public static void Run(string levelPath, string scenePath)
    {
        var headerLines = new List<string>();
        List<Entity> entities = ReadMap(levelPath, headerLines);

        // The sun of the level: "sun_angles" "pitch yaw roll" of the worldspawn (30 135 0 when it has none, like the game).
        double sunPitch = 30, sunYaw = 135;
        string sunAngles = entities[0].Get("sun_angles");
        if (sunAngles != null)
        {
            string[] numbers = sunAngles.Split(' ');
            sunPitch = Parse(numbers[0]);
            sunYaw = Parse(numbers[1]);
        }
        Vec towardsSun = Direction(sunYaw, sunPitch);

        Vec eyes = new Vec(CameraOrigin[0], CameraOrigin[1], CameraOrigin[2] + EyesAboveOrigin);
        Vec forward = Direction(CameraYaw, CameraPitch);
        List<Plane> view = MakeView(eyes, forward);

        // Every brush of the map (the monsters have none) with its planes, its box and how its faces stop a ray; then the
        // rays decide which of them stay (see Visibility.cs).
        string texturesFolder = Path.Combine(Path.GetDirectoryName(levelPath), "..", "Textures");
        var allBrushes = new List<Brush>();
        var brushesOfEntities = new List<List<Brush>>();
        Dictionary<string, string> layerNames = FindLayerNames(entities);
        foreach (Entity entity in entities)
        {
            string layerName = FindLayerName(entity, layerNames);
            bool isClassLeftOut = Array.IndexOf(ClassesLeftOut, entity.Get("classname")) >= 0;
            var ofEntity = new List<Brush>();
            foreach (List<string> lines in entity.Brushes)
            {
                var brush = new Brush { Planes = ReadBrushPlanes(lines), Faces = new FaceKind[lines.Count] };
                for (int i = 0; i < lines.Count; ++i)
                    brush.Faces[i] = FindTextureKind(ReadFaceTexture(lines[i]), texturesFolder);
                if (!FindBrushBox(brush.Planes, out brush.Box))
                    throw new Exception("A brush without corners in entity " + entity.Get("classname"));
                bool isSky = false;
                foreach (string line in lines)
                    isSky |= ReadFaceTexture(line) == "Common/Sky";
                brush.IsLeftOut = isClassLeftOut || IsLeftOut(brush.Box, layerName, isSky);
                ofEntity.Add(brush);
                allBrushes.Add(brush);
            }
            brushesOfEntities.Add(ofEntity);
        }
        FindSeenBrushes(allBrushes, eyes, forward, towardsSun);

        int brushesBefore = 0, brushesAfter = 0, pointsBefore = 0, pointsAfter = 0;
        var kept = new List<Entity>();
        for (int e = 0; e < entities.Count; ++e)
        {
            Entity entity = entities[e];
            string className = entity.Get("classname");
            brushesBefore += entity.Brushes.Count;

            // The player start becomes the camera of the menu.
            if (className == "info_player_start")
            {
                entity.Set("origin", string.Format(CultureInfo.InvariantCulture, "{0} {1} {2}", CameraOrigin[0],
                                                   CameraOrigin[1], CameraOrigin[2]));
                entity.Set("angle", CameraYaw.ToString(CultureInfo.InvariantCulture));
                entity.Set("pitch", CameraPitch.ToString(CultureInfo.InvariantCulture));
                kept.Add(entity);
                continue;
            }

            // Nobody moves in the menu.
            if (className.StartsWith("monster_"))
                continue;

            // The brushes the rays kept.
            var brushes = new List<List<string>>();
            for (int b = 0; b < entity.Brushes.Count; ++b)
                if ((brushesOfEntities[e][b].IsKept || IsAlwaysKept(brushesOfEntities[e][b].Box)) &&
                    !brushesOfEntities[e][b].IsLeftOut)
                    brushes.Add(entity.Brushes[b]);
            entity.Brushes = brushes;
            brushesAfter += brushes.Count;

            // A point entity (a model, a lamp, a fire): by a box around its origin.
            string origin = entity.Get("origin");
            if (origin != null && entity.Brushes.Count == 0)
            {
                ++pointsBefore;
                string[] numbers = origin.Split(' ');
                Vec position = new Vec(Parse(numbers[0]), Parse(numbers[1]), Parse(numbers[2]));
                Box point = new Box { Min = position, Max = position };
                if (Array.IndexOf(ClassesLeftOut, className) >= 0 ||
                    IsLeftOut(point, FindLayerName(entity, layerNames), false))
                    continue;
                bool isLight = className != "misc_model";
                double half = isLight ? LightHalfSize : ModelHalfSize;
                Box box = new Box { Min = position - new Vec(half, half, half), Max = position + new Vec(half, half, half) };
                if (!MayBeSeen(box, view, towardsSun) && !IsAlwaysKept(point))
                    continue;
                ++pointsAfter;
                kept.Add(entity);
                continue;
            }

            // The world, the layers and the reflection probes stay even when empty; a group or a water left without brushes
            // goes.
            bool isLayer = entity.Get("_tb_type") == "_tb_layer";
            bool alwaysKept = className == "worldspawn" || isLayer || className == "env_reflection";
            if (alwaysKept || entity.Brushes.Count > 0)
                kept.Add(entity);
        }

        WriteMap(scenePath, headerLines, kept, Path.GetFileName(levelPath));
        Console.WriteLine(string.Format("Menu scene: {0} of {1} brushes, {2} of {3} point entities kept -> {4}", brushesAfter,
                                        brushesBefore, pointsAfter, pointsBefore, scenePath));
    }
}
