using System;
using System.Collections.Generic;

// The square of the battle south of the lake and the streets of the town (see Build/Plans/LevelExpansion.html): crooked
// and narrow, as an old town grows, not laid out with a ruler.
//
// The square is a quay of old flagstones on a wall of blocks: where it meets the lake its edge drops to the water. It is
// cut into triangles from its middle (a fan), every one a column from below the water up to the paving; the walls
// between them are of nodraw, only the outline is of blocks:
//
//          edge of the square (blocks)
//         ___________________
//         \  \     |     /  /      every triangle: the middle and one edge of the outline
//          \   \   |   /   /
//           \    \ | /    /
//            -----(+)-----         (+) the middle
//
// A street is a smooth line through the points of the plan (a Catmull-Rom curve, as the plan draws it), a point every
// 1.5 m (3 m for the streets far away). Across every point it is as wide as the street, so two neighbouring points give
// a strip of four corners, cut into two triangles:
//
//        L0 ________ L1         L, R: left and right of the line, half the width away; every corner lies a few units
//          |      / |           over the ground there (Terrain.MeshHeight), so the street follows the hills and
//   line ->|    /   |           neither floats nor sinks
//          |  /     |
//        R0 /_______| R1
//
// Every triangle becomes a column (LevelBuilder.TriangleColumn) of cobblestones for the streets, of mud for the lanes;
// its walls and bottom are of nodraw. Where two streets cross, one lies a unit over the other (Lift), so their tops never
// meet in one plane and flicker. Where a street would cross a river there is a gap for now: its bridge comes later.
//
// Puddles of rain lie on them (see BuildPuddles): long ones in the ruts of the streets, round ones on the square. A puddle
// is a flat slab a little over the street, its top a picture of the water cut out by the alpha (Puddle_A..C, see
// Tools/TextureGenerator/PuddleTextures.cs), its sides and bottom nodraw, so only the water shows. On a street its top
// is tilted as the street under it (water on a slope of a few percent shows no slope), and it lies only where that
// street is one plane under it (not over a bend of the hill, where it would float over one corner).
//
// Plan coordinates are meters (x east, y north); map units are 32 to the meter.
public static class Streets
{
    const string Flagstones = "Episode1/Floor_MossyFlagstone";
    const string Blocks = "Episode1/Pillar_MossyBlocks";
    const string Cobblestones = "Episode1/Floor_Cobblestones";
    const string Mud = "Episode1/Floor_Mud";
    const string NoDraw = "Common/NoDraw";

    // The paving of the square: 2 units over the ground; its wall goes down below the edge of the water.
    const double SquareTop = Terrain.Ground + 2, SquareBottom = Terrain.Water - 32;

    // How far the streets lie over the ground: Lift, and one unit more for every other street.
    const double Lift = 3;

    // A street of the plan: { width in meters, 1 if it is backdrop (beyond where the player goes: built coarser) } and
    // its points.
    class Street
    {
        public double Width;
        public bool IsBackdrop;
        public double[][] Points;
        public Street(double width, bool isBackdrop, params double[][] points)
        {
            Width = width; IsBackdrop = isBackdrop; Points = points;
        }
    }

    static double[] P(double x, double y) { return new double[] { x, y }; }

    // The streets of the plan: those of the south shore, the west shore and the mouth of the east river, where the
    // player goes; then the backdrop: the north shore and the hill behind it, the south behind the square, the land
    // beyond the rivers.
    static readonly Street[] Plan = {
        // The south shore: the shore street on both sides of the square, the crooked street and the west street from the
        // square, the lanes south (they lead on in 0.6) and between.
        new Street(4, false, P(-94, -36), P(-84, -52), P(-66, -62), P(-46, -67), P(-26, -70), P(-10, -68)),
        new Street(4, false, P(35, -66), P(52, -67), P(70, -62), P(86, -58), P(100, -52), P(112, -40), P(124, -24),
                   P(138, -10)),
        new Street(5, false, P(34, -90), P(48, -95), P(60, -91), P(72, -97), P(90, -99), P(104, -95), P(118, -103),
                   P(136, -106), P(150, -100), P(166, -108), P(184, -106), P(200, -112)),
        new Street(5, false, P(-11, -88), P(-26, -94), P(-40, -89), P(-56, -95), P(-72, -93), P(-88, -99), P(-104, -95),
                   P(-122, -101), P(-140, -96), P(-160, -102), P(-182, -97), P(-204, -102)),
        new Street(4, false, P(10, -99), P(6, -112), P(12, -124), P(8, -138), P(12, -150)),
        new Street(3, false, P(104, -95), P(110, -112), P(104, -126), P(108, -142)),
        new Street(3, false, P(-72, -93), P(-78, -110), P(-70, -124), P(-76, -142)),
        new Street(3, false, P(60, -91), P(64, -80), P(58, -72), P(62, -65)),
        new Street(2.5, false, P(136, -106), P(134, -88), P(140, -74), P(132, -58), P(138, -40), P(136, -24)),
        new Street(3, false, P(-40, -89), P(-44, -78), P(-38, -69)),
        new Street(2.5, false, P(166, -108), P(172, -86), P(166, -66), P(176, -48), P(170, -28), P(182, -16)),
        // The west shore: the mill street, the shore lane, the back street and the lanes between them.
        new Street(4, false, P(-122, -101), P(-118, -82), P(-126, -62), P(-116, -42), P(-122, -20), P(-114, 0),
                   P(-120, 22), P(-112, 44), P(-124, 62)),
        new Street(3, false, P(-94, -36), P(-100, -16), P(-104, 6), P(-98, 28), P(-92, 48)),
        new Street(4, false, P(-160, -102), P(-152, -80), P(-160, -58), P(-150, -36), P(-158, -12), P(-148, 12),
                   P(-156, 36), P(-150, 56)),
        new Street(2.5, false, P(-116, -42), P(-134, -48), P(-150, -36)),
        new Street(2.5, false, P(-120, 22), P(-136, 16), P(-148, 12)),
        // The east shore at the mouth of the river: the landing.
        new Street(4, false, P(138, -10), P(156, -14), P(176, -9), P(196, -15)),
        // Backdrop: the north shore and the hill.
        new Street(4, true, P(-172, 106), P(-146, 102), P(-118, 110), P(-90, 103), P(-60, 112), P(-30, 106), P(0, 113),
                   P(30, 106), P(60, 115), P(90, 106), P(120, 112), P(150, 104), P(180, 110)),
        new Street(4, true, P(-168, 140), P(-136, 132), P(-104, 142), P(-70, 135), P(-36, 146), P(0, 137), P(34, 147),
                   P(70, 139), P(104, 149), P(140, 140), P(176, 147)),
        new Street(3, true, P(-160, 172), P(-118, 178), P(-76, 168), P(-30, 180), P(16, 170), P(60, 182), P(104, 172),
                   P(150, 180), P(184, 174)),
        new Street(3, true, P(-90, 103), P(-98, 122), P(-104, 142), P(-96, 160), P(-104, 178)),
        new Street(3, true, P(0, 113), P(-6, 126), P(0, 137), P(-8, 156), P(-2, 175)),
        new Street(3, true, P(90, 106), P(98, 124), P(104, 149), P(96, 166), P(104, 180)),
        new Street(3, true, P(132, 42), P(150, 52), P(168, 46), P(190, 56)),
        new Street(3, true, P(134, 74), P(156, 80), P(176, 72), P(192, 82)),
        new Street(4, true, P(-204, -132), P(-170, -126), P(-134, -134), P(-96, -127), P(-58, -136), P(-20, -129),
                   P(20, -137), P(58, -128), P(96, -136), P(136, -127), P(172, -135), P(204, -129)),
        // Backdrop: beyond the rivers.
        new Street(4, true, P(240, -140), P(248, -100), P(238, -60), P(250, -24), P(240, 12), P(252, 50), P(242, 90),
                   P(254, 130), P(244, 170), P(252, 205)),
        new Street(3, true, P(268, -120), P(274, -70), P(264, -20), P(276, 30), P(266, 90), P(278, 150)),
        new Street(4, true, P(-236, -140), P(-228, -96), P(-240, -56), P(-230, -14), P(-242, 30), P(-232, 74),
                   P(-242, 120), P(-234, 170)),
    };

    // The streets of the plan as the town lays its houses along them (see Town.cs): the smooth line (meters, a point
    // every 1.5 m), the width (meters), and whether it is backdrop.
    public class Path
    {
        public List<double[]> Line;
        public double Width;
        public bool IsBackdrop;
    }

    public static List<Path> Paths()
    {
        List<Path> paths = new List<Path>();
        foreach (Street street in Plan)
            paths.Add(new Path { Line = Smooth(street.Points, 1.5), Width = street.Width, IsBackdrop = street.IsBackdrop });
        return paths;
    }

    // The square: a fan of columns from its middle, flagstones on top, blocks on the outline, nodraw between them.
    public static List<LevelBuilder.Brush> BuildSquare()
    {
        List<LevelBuilder.Brush> brushes = new List<LevelBuilder.Brush>();
        double[][] outline = Terrain.Square;
        double middleX = 0, middleY = 0;
        foreach (double[] point in outline)
        {
            middleX += point[0] * 32 / outline.Length;
            middleY += point[1] * 32 / outline.Length;
        }

        for (int i = 0; i < outline.Length; i++)
        {
            double[] p = outline[i], q = outline[(i + 1) % outline.Length];
            LevelBuilder.Vec m = new LevelBuilder.Vec(middleX, middleY, SquareTop);
            LevelBuilder.Vec a = new LevelBuilder.Vec(p[0] * 32, p[1] * 32, SquareTop);
            LevelBuilder.Vec b = new LevelBuilder.Vec(q[0] * 32, q[1] * 32, SquareTop);
            LevelBuilder.Brush column = LevelBuilder.TriangleColumn(m, a, b, SquareBottom, Flagstones, NoDraw);

            // The wall on the edge a-b is the one of the outline: its face is the side whose plane goes through a and b
            // (the second face of the column, see TriangleColumn: the walls follow m-a, a-b, b-m).
            column.Faces[2].Texture = Blocks;
            brushes.Add(column);
        }
        return brushes;
    }

    // The streets, those where the player goes (isBackdrop false) or the backdrop.
    public static List<LevelBuilder.Brush> BuildStreets(bool isBackdrop)
    {
        List<LevelBuilder.Brush> brushes = new List<LevelBuilder.Brush>();
        for (int index = 0; index < Plan.Length; index++)
        {
            Street street = Plan[index];
            if (street.IsBackdrop != isBackdrop) continue;

            string top = street.Width >= 4 ? Cobblestones : Mud;
            double lift = Lift + index % 2;
            List<double[]> line = Smooth(street.Points, isBackdrop ? 3 : 1.5);
            double half = street.Width * 32 / 2;

            // The corners left and right of every point: half the width away, across the direction of the line there
            // (from the point before to the point after).
            List<LevelBuilder.Vec> left = new List<LevelBuilder.Vec>(), right = new List<LevelBuilder.Vec>();
            for (int i = 0; i < line.Count; i++)
            {
                double[] before = line[Math.Max(i - 1, 0)], after = line[Math.Min(i + 1, line.Count - 1)];
                double dx = after[0] - before[0], dy = after[1] - before[1], length = Math.Sqrt(dx * dx + dy * dy);
                double nx = -dy / length, ny = dx / length;
                double x = line[i][0] * 32, y = line[i][1] * 32;
                left.Add(OnGround(x + nx * half, y + ny * half, lift));
                right.Add(OnGround(x - nx * half, y - ny * half, lift));
            }

            for (int i = 0; i + 1 < line.Count; i++)
            {
                LevelBuilder.Vec[][] triangles = {
                    new[] { left[i], right[i], right[i + 1] }, new[] { left[i], right[i + 1], left[i + 1] } };
                foreach (LevelBuilder.Vec[] t in triangles)
                {
                    // Over a river: left out (a gap until its bridge). A sliver (a sharp bend): left out too.
                    if (Math.Min(t[0].Z, Math.Min(t[1].Z, t[2].Z)) < Terrain.Water + lift + 8) continue;
                    if ((t[1] - t[0]).Cross(t[2] - t[0]).Length() < 64) continue;
                    double bottom = Math.Min(t[0].Z, Math.Min(t[1].Z, t[2].Z)) - 24;
                    brushes.Add(LevelBuilder.TriangleColumn(t[0], t[1], t[2], bottom, top, NoDraw));
                }
            }
        }
        return brushes;
    }

    // ---------- puddles ----------

    const string RoundPuddle = "Episode1/Puddle_A", OvalPuddle = "Episode1/Puddle_B", LongPuddle = "Episode1/Puddle_C";

    // The top of a puddle lies PuddleRise units over the street; the street under its corners may bend from one plane by
    // PuddleBend at most (so it floats at most a unit anywhere). Its slab goes PuddleDepth units below the lowest corner.
    const double PuddleRise = 0.25, PuddleBend = 0.75, PuddleDepth = 2;

    // The long puddle fills about 0.42 of its picture across (see PuddleTextures, its stretch): its slab is that much wider
    // than the water seen.
    const double LongPuddleFill = 0.42;

    // A puddle: a slab of length x width (map units) with its middle at (x, y), turned by angle (radians from east) from
    // bottom to top; its top shows texture fitted to it, the picture's width along its length.
    static LevelBuilder.Brush Puddle(double x, double y, double angle, double length, double width, double bottom,
                                     double top, string texture)
    {
        return Puddle(x, y, angle, length, width, bottom, top, texture, null);
    }

    // The corners of a puddle, in the order Puddle lays them (back left, back right, front right, front left).
    static double[][] PuddleCorners(double x, double y, double angle, double length, double width)
    {
        double c = Math.Cos(angle), s = Math.Sin(angle);
        double[][] signs = { new double[] { -1, -1 }, new double[] { 1, -1 }, new double[] { 1, 1 }, new double[] { -1, 1 } };
        double[][] corners = new double[4][];
        for (int i = 0; i < 4; i++)
        {
            double a = signs[i][0] * length / 2, b = signs[i][1] * width / 2;
            corners[i] = new double[] { x + c * a - s * b, y + s * a + c * b };
        }
        return corners;
    }

    // The same with its top tilted: through the three points of topPlane (the first three corners at their heights).
    static LevelBuilder.Brush Puddle(double x, double y, double angle, double length, double width, double bottom,
                                     double top, string texture, LevelBuilder.Vec[] topPlane)
    {
        LevelBuilder.Vec along = new LevelBuilder.Vec(Math.Cos(angle), Math.Sin(angle), 0);
        LevelBuilder.Vec across = new LevelBuilder.Vec(-Math.Sin(angle), Math.Cos(angle), 0);
        LevelBuilder.Vec middle = new LevelBuilder.Vec(x, y, top);
        double[] polygon = new double[8];
        double[][] signs = { new double[] { -1, -1 }, new double[] { 1, -1 }, new double[] { 1, 1 }, new double[] { -1, 1 } };
        for (int i = 0; i < 4; i++)
        {
            LevelBuilder.Vec corner = middle + along * (signs[i][0] * length / 2) + across * (signs[i][1] * width / 2);
            polygon[i * 2] = corner.X;
            polygon[i * 2 + 1] = corner.Y;
        }
        LevelBuilder.Brush brush = LevelBuilder.Prism('z', polygon, bottom, top, LevelBuilder.All(NoDraw));

        // The texture on the top: U along the length, V across it (the axes of a floor, see TextureAxes, turned by angle),
        // 64 pixels over each; pixel 0 at the back left corner: a pixel is dot(p, axis) / scale + offset.
        foreach (LevelBuilder.Face face in brush.Faces)
        {
            if (face.Normal.Z < 0.5) continue;
            if (topPlane != null)
            {
                face.Point = topPlane[0];
                LevelBuilder.Vec normal = (topPlane[1] - topPlane[0]).Cross(topPlane[2] - topPlane[0]).Normalized();
                face.Normal = normal.Z < 0 ? -normal : normal;
            }
            face.Texture = texture;
            face.HasOwnAxes = true;
            face.AxisU = along;
            face.AxisV = -across;
            face.ScaleU = length / 64;
            face.ScaleV = width / 64;
            face.OffsetU = -(middle - along * (length / 2)).Dot(face.AxisU) / face.ScaleU;
            face.OffsetV = -(middle + across * (width / 2)).Dot(face.AxisV) / face.ScaleV;
        }
        return brush;
    }

    // The puddles: in the ruts of the streets where the player goes, and on the square. Placed by fixed seeds, so every run
    // lays them in the same places.
    static List<LevelBuilder.Brush> BuildPuddles()
    {
        List<LevelBuilder.Brush> brushes = new List<LevelBuilder.Brush>();

        // The lines of the streets (map units), to keep the puddles away from where another street crosses (it lies a
        // unit higher and would cover the water).
        List<List<double[]>> lines = new List<List<double[]>>();
        for (int index = 0; index < Plan.Length; index++)
            lines.Add(Smooth(Plan[index].Points, 1.5));

        for (int index = 0; index < Plan.Length; index++)
        {
            Street street = Plan[index];
            if (street.IsBackdrop) continue;
            Random random = new Random(1000 + index);
            bool isMud = street.Width < 4;
            double lift = Lift + index % 2, half = street.Width * 32 / 2;
            List<double[]> line = lines[index];

            // A puddle spans the strip from the point i to the point i + 2 (3 m), not at the ends (the crossings).
            for (int i = 3; i + 5 < line.Count; i++)
            {
                if (random.NextDouble() > (isMud ? 0.22 : 0.12)) continue;

                // The strip under it, as BuildStreets lays it: the corners left and right of the points i to i + 2, and
                // its triangles.
                List<LevelBuilder.Vec> left = new List<LevelBuilder.Vec>(), right = new List<LevelBuilder.Vec>();
                for (int k = i; k <= i + 2; k++)
                {
                    double[] before = line[Math.Max(k - 1, 0)], after = line[Math.Min(k + 1, line.Count - 1)];
                    double dx = after[0] - before[0], dy = after[1] - before[1], length = Math.Sqrt(dx * dx + dy * dy);
                    double nx = -dy / length, ny = dx / length;
                    left.Add(OnGround(line[k][0] * 32 + nx * half, line[k][1] * 32 + ny * half, lift));
                    right.Add(OnGround(line[k][0] * 32 - nx * half, line[k][1] * 32 - ny * half, lift));
                }
                List<LevelBuilder.Vec[]> strip = new List<LevelBuilder.Vec[]>();
                for (int k = 0; k + 1 < left.Count; k++)
                {
                    strip.Add(new[] { left[k], right[k], right[k + 1] });
                    strip.Add(new[] { left[k], right[k + 1], left[k + 1] });
                }

                // Along the street, in a rut: a quarter of the width left or right of its middle.
                double ax = line[i + 2][0] - line[i][0], ay = line[i + 2][1] - line[i][1];
                double angle = Math.Atan2(ay, ax);
                double rut = (random.NextDouble() < 0.5 ? -1 : 1) * street.Width * 32 * (0.15 + 0.12 * random.NextDouble());
                double x = line[i + 1][0] * 32 - Math.Sin(angle) * rut, y = line[i + 1][1] * 32 + Math.Cos(angle) * rut;
                if (IsNearAnotherStreet(lines, index, x, y)) continue;

                // Long in a rut (0.4..0.55 m of water across), now and then an oval one; never wider than the street.
                bool isLong = random.NextDouble() < 0.75;
                double puddleLength = 32 * (1.2 + 1.4 * random.NextDouble());
                double water = 32 * (0.4 + 0.15 * random.NextDouble());
                double puddleWidth = Math.Min(isLong ? water / LongPuddleFill : water * 1.6, street.Width * 32 * 0.6);

                // The height of the street under every corner (each must lie on the strip), and the plane through the
                // first three: the fourth may be off it by PuddleBend at most.
                double[][] corners = PuddleCorners(x, y, angle, puddleLength, puddleWidth);
                LevelBuilder.Vec[] points = new LevelBuilder.Vec[4];
                bool isOnStrip = true;
                for (int k = 0; k < 4 && isOnStrip; k++)
                {
                    double? z = HeightOn(strip, corners[k][0], corners[k][1]);
                    if (z == null || z.Value < Terrain.Water + lift + 8) isOnStrip = false;
                    else points[k] = new LevelBuilder.Vec(corners[k][0], corners[k][1], z.Value + PuddleRise);
                }
                if (!isOnStrip) continue;
                // The fourth corner on the plane of the other three: d = c + (a - b) in a parallelogram.
                double fourth = points[2].Z + points[0].Z - points[1].Z;
                if (Math.Abs(fourth - points[3].Z) > PuddleBend) continue;
                // The plane is lifted where the fourth corner is higher, so no corner sinks.
                double raise = Math.Max(0, points[3].Z - fourth);
                for (int k = 0; k < 3; k++) points[k] = points[k] + new LevelBuilder.Vec(0, 0, raise);
                double lowest = Math.Min(Math.Min(points[0].Z, points[1].Z), Math.Min(points[2].Z, points[3].Z));
                double highest = Math.Max(Math.Max(points[0].Z, points[1].Z), Math.Max(points[2].Z, points[3].Z));
                brushes.Add(Puddle(x, y, angle, puddleLength, puddleWidth, lowest - PuddleDepth, highest + 1,
                                   isLong ? LongPuddle : OvalPuddle, new[] { points[0], points[1], points[2] }));
                i += 4;
            }
        }

        // The square: flat, so the puddles may lie anywhere on it a meter from its edge, round and oval, not on each other.
        Random squareRandom = new Random(77);
        List<double[]> placed = new List<double[]>();
        double minimumX = double.MaxValue, maximumX = double.MinValue, minimumY = double.MaxValue, maximumY = double.MinValue;
        foreach (double[] point in Terrain.Square)
        {
            minimumX = Math.Min(minimumX, point[0] * 32); maximumX = Math.Max(maximumX, point[0] * 32);
            minimumY = Math.Min(minimumY, point[1] * 32); maximumY = Math.Max(maximumY, point[1] * 32);
        }
        for (int attempt = 0; attempt < 200 && placed.Count < 10; attempt++)
        {
            double size = 32 * (1.2 + 1.2 * squareRandom.NextDouble());
            double x = minimumX + (maximumX - minimumX) * squareRandom.NextDouble();
            double y = minimumY + (maximumY - minimumY) * squareRandom.NextDouble();
            double angle = squareRandom.NextDouble() * Math.PI;
            if (Terrain.DistanceToSquare(x, y) > -(size * 0.75 + 32)) continue;
            bool overlaps = false;
            foreach (double[] other in placed)
                if (Math.Sqrt((x - other[0]) * (x - other[0]) + (y - other[1]) * (y - other[1])) < (size + other[2]) * 0.75)
                    overlaps = true;
            if (overlaps) continue;
            placed.Add(new double[] { x, y, size });
            bool isRound = squareRandom.NextDouble() < 0.5;
            double top = SquareTop + PuddleRise;
            brushes.Add(Puddle(x, y, angle, size, isRound ? size : size * 0.75, top - PuddleDepth, top,
                               isRound ? RoundPuddle : OvalPuddle));
        }
        return brushes;
    }

    // The height of the triangles at (x, y) (map units), on the first one that holds it; null if none does. In a triangle
    // a, b, c the point is a + u (b - a) + v (c - a) with u, v >= 0 and u + v <= 1 (its barycentric coordinates), and the
    // height is found the same way.
    static double? HeightOn(List<LevelBuilder.Vec[]> triangles, double x, double y)
    {
        foreach (LevelBuilder.Vec[] t in triangles)
        {
            double bx = t[1].X - t[0].X, by = t[1].Y - t[0].Y, cx = t[2].X - t[0].X, cy = t[2].Y - t[0].Y;
            double px = x - t[0].X, py = y - t[0].Y, determinant = bx * cy - by * cx;
            if (Math.Abs(determinant) < 1e-9) continue;
            double u = (px * cy - py * cx) / determinant, v = (bx * py - by * px) / determinant;
            if (u >= -1e-6 && v >= -1e-6 && u + v <= 1 + 1e-6)
                return t[0].Z + u * (t[1].Z - t[0].Z) + v * (t[2].Z - t[0].Z);
        }
        return null;
    }

    // Whether (x, y) (map units) is within 1 m of the side of a street other than index.
    static bool IsNearAnotherStreet(List<List<double[]>> lines, int index, double x, double y)
    {
        for (int other = 0; other < lines.Count; other++)
        {
            if (other == index) continue;
            double reach = (Plan[other].Width / 2 + 1) * 32;
            foreach (double[] point in lines[other])
            {
                double dx = point[0] * 32 - x, dy = point[1] * 32 - y;
                if (dx * dx + dy * dy < reach * reach) return true;
            }
        }
        return false;
    }

    // A corner of a street: lift units over the ground at (x, y), rounded to a hundredth of a unit.
    static LevelBuilder.Vec OnGround(double x, double y, double lift)
    {
        return new LevelBuilder.Vec(x, y, Math.Round(Terrain.MeshHeight(x, y) + lift, 2));
    }

    // A smooth line through the points (meters): a Catmull-Rom curve, which passes through every point and bends evenly
    // between them, a point about every spacing meters. Between the points p1 and p2 it is
    //   0.5 * (2 p1 + (p2 - p0) t + (2 p0 - 5 p1 + 4 p2 - p3) t^2 + (3 p1 - p0 - 3 p2 + p3) t^3),  t from 0 to 1,
    // where p0 and p3 are the points before and after (the first and last point stand in for themselves at the ends).
    static List<double[]> Smooth(double[][] points, double spacing)
    {
        List<double[]> line = new List<double[]>();
        for (int i = 0; i + 1 < points.Length; i++)
        {
            double[] p0 = points[Math.Max(i - 1, 0)], p1 = points[i], p2 = points[i + 1];
            double[] p3 = points[Math.Min(i + 2, points.Length - 1)];
            double distance = Math.Sqrt((p2[0] - p1[0]) * (p2[0] - p1[0]) + (p2[1] - p1[1]) * (p2[1] - p1[1]));
            int steps = Math.Max(2, (int)Math.Ceiling(distance / spacing));
            for (int k = 0; k < steps; k++)
            {
                double t = (double)k / steps, t2 = t * t, t3 = t2 * t;
                double[] point = new double[2];
                for (int c = 0; c < 2; c++)
                    point[c] = 0.5 * (2 * p1[c] + (p2[c] - p0[c]) * t + (2 * p0[c] - 5 * p1[c] + 4 * p2[c] - p3[c]) * t2 +
                                      (3 * p1[c] - p0[c] - 3 * p2[c] + p3[c]) * t3);
                line.Add(point);
            }
        }
        line.Add(points[points.Length - 1]);
        return line;
    }

    public static void Run(string mapPath)
    {
        // Three layers, by how far apart their luxels are: the square where the player fights (12.5 cm), the streets where
        // the player goes (25 cm), the streets of the backdrop (1 m, as the ground).
        List<LevelBuilder.Brush> square = BuildSquare(), streets = BuildStreets(false), backdrop = BuildStreets(true);
        LevelBuilder.WriteLayer(mapPath, "Square", square, null, null, null);
        Dictionary<string, string> scale2 = new Dictionary<string, string>(), scale8 = new Dictionary<string, string>();
        scale2["_lightmap_scale"] = "2";
        scale8["_lightmap_scale"] = "8";
        LevelBuilder.WriteLayer(mapPath, "Streets", streets, null, null, null, scale2);
        LevelBuilder.WriteLayer(mapPath, "Backdrop streets", backdrop, null, null, null, scale8);
        List<LevelBuilder.Brush> puddles = BuildPuddles();
        LevelBuilder.WriteLayer(mapPath, "Puddles", puddles, null, null, null);
        Console.WriteLine("Streets: the square " + square.Count + " brushes, the streets " + streets.Count +
                          ", the backdrop " + backdrop.Count + ", puddles " + puddles.Count);
    }
}
