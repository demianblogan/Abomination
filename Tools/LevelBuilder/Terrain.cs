using System;
using System.Collections.Generic;

// The ground of the town around the lake (see Build/Plans/LevelExpansion.html and DESIGN.md, "The town around the lake"):
// uneven, wavy land with hills on all sides, cut by the lake and the two rivers, and closed by the box of the sky.
//
// The land is a grid of heights, a point every Cell units, and every square of the grid is cut into two triangles. Every
// triangle becomes a brush of its own: its sloped top is the ground, three walls stand straight down from its edges, and
// a flat bottom closes it a meter under its lowest corner. Brushes, because collision, the lightmap, the navmesh and the
// shadows all come from brushes; one per triangle, because a brush must be convex and a hill is not.
//
//        seen from above:                          one triangle, from the side:
//        +-----+-----+-----+                           top (the ground) through the three corners
//        |    /|    /|    /|                          /‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾\___
//        |  /  |  /  |  /  |   a point every Cell      |                       |   walls straight down
//        |/    |/    |/    |   (8 m), two triangles    |_______________________|   bottom: 1 m under the lowest corner
//        +-----+-----+-----+   in every square
//
// The heights are: the island level (Ground), plus waves of noise (a meter or so), plus the hills of the plan, falling
// to the edge of the water (Water) along the shores over BankWidth, and flattened round the square of the battle.
//
// Under the water the bed goes on down: shallow at the shores, deepest (3 m in the lake, 2 m in the rivers) once 12 m
// out, and uneven. Round the stone of the island it rises again into a shoal of mud and stones at its foot, so it stands on
// the bed and not over a pit; but not under the bridge, which is there because the water is deep: the bed is at its depth
// there, and the piers and the stone of the island go down to it. Inside the island there are no triangles: the island
// is there.
// Under all of it lies one slab of mud, deeper than the deepest bed, so no gap ever opens into the void.
//
// The whole layer has a lightmap scale of 8: a luxel every meter instead of 12.5 cm (see World::MapBrush::lightmapScale),
// or the ground would not fit into the lightmap.
//
// The walls and the bottom of every triangle are never seen (buried under the triangles next to it, the bed of the lake or
// the walls of the sky): they are of nodraw, neither drawn nor lit (see World::NoDrawTextureName).
//
// Plan coordinates are meters (x east, y north, the door of the chapel at y 0); map units are 32 to the meter.
public static class Terrain
{
    const string Sky = "Common/Sky";
    const string Mud = "Episode1/Floor_Mud";
    const string DeadGrass = "Episode1/Floor_DeadGrass";
    const string NoDraw = "Common/NoDraw";

    // The heights of the island (its ground) and of the edge of the water, where the shores meet the bed (as in
    // Courtyard.cs; the stone of the island goes down to Water - 32, at the bridge down to the slab under the bed).
    public const double Ground = -48, Water = -128;

    // How deep the bed goes under the edge of the water: in the lake and in the rivers; how far out it gets there (12 m);
    // how high the shoal at the foot of the island stands over the edge of the water, how wide it is, and how far from the
    // bridge it begins and is whole again.
    const double LakeDepth = 96, RiverDepth = 64, DeepAfter = 384, ShoalHeight = 16, ShoalWidth = 192;
    const double ShoalFromBridge = 288, ShoalWholeFromBridge = 640;

    // The slab of mud under everything: its top below the deepest bed.
    public const double BedSlabTop = Water - LakeDepth - 64;

    // The box of the sky round the whole town: walls at the edges of the land, its top 64 m up (the hills rise 14 m, the
    // houses and trees on them as much again).
    public const double Left = -8448, Right = 9728, South = -4864, North = 7168, SkyBottom = BedSlabTop - 96, SkyTop = 2048;

    // The grid: a point every 8 m.
    const double Cell = 256;

    // How wide the slope from the bed up to the land is along the shores (5 m), and how far round the square of the battle
    // the land is flattened (12 m).
    const double BankWidth = 160, SquareMargin = 384;

    // Where the monsters can walk, x0 y0 x1 y1 (see World::BuildNavMeshGeometry): the island, the bridge and the square
    // of the battle, about as large as the whole level was before the town. The navmesh of all of the town would be far
    // too large to build as it is built now; the streets get theirs when the fights reach them.
    const string NavMeshBounds = "-1280 -3520 2560 2080";

    // The stair house of the crypt (see Courtyard.cs): its pit goes down below the bed, so the bed is left out there.
    const double StairLeft = 800, StairRight = 992, StairSouth = 480, StairNorth = 800;

    // The stone standing in the water, { x0, y0, x1, y1 } in map units (see Courtyard.cs): the island (an L: the courtyard
    // and the part north of it, wider to the east) and the bridge to the square, its cutwaters included.
    static readonly double[][] Island = {
        new double[] { -320, -704, 960, -176 }, new double[] { -320, -176, 1440, 1888 } };
    static readonly double[][] Bridge = { new double[] { 240, -1984, 528, -704 } };

    // The water of the plan, in meters: the lake round the island, the river from the east into it, the river out of it to
    // the west. Both rivers turn north behind the houses and leave the town there.
    static readonly double[][] Lake = {
        new double[] { -70, -55 }, new double[] { -85, -25 }, new double[] { -92, 15 }, new double[] { -82, 55 },
        new double[] { -60, 85 }, new double[] { -20, 98 }, new double[] { 25, 94 }, new double[] { 60, 100 },
        new double[] { 95, 90 }, new double[] { 114, 62 }, new double[] { 121, 30 }, new double[] { 120, 0 },
        new double[] { 112, -30 }, new double[] { 92, -50 }, new double[] { 55, -60 }, new double[] { 15, -62 },
        new double[] { -30, -63 } };
    static readonly double[][] RiverEast = {
        new double[] { 118, 26 }, new double[] { 150, 31 }, new double[] { 178, 27 }, new double[] { 196, 36 },
        new double[] { 204, 62 }, new double[] { 198, 96 }, new double[] { 206, 130 }, new double[] { 200, 170 },
        new double[] { 208, 235 }, new double[] { 230, 235 }, new double[] { 222, 170 }, new double[] { 228, 130 },
        new double[] { 220, 96 }, new double[] { 226, 62 }, new double[] { 220, 30 }, new double[] { 204, 12 },
        new double[] { 180, 5 }, new double[] { 150, 7 }, new double[] { 119, -6 } };
    static readonly double[][] RiverWest = {
        new double[] { -74, 80 }, new double[] { -104, 90 }, new double[] { -136, 84 }, new double[] { -166, 92 },
        new double[] { -180, 116 }, new double[] { -174, 150 }, new double[] { -182, 190 }, new double[] { -176, 235 },
        new double[] { -200, 235 }, new double[] { -204, 190 }, new double[] { -196, 150 }, new double[] { -202, 116 },
        new double[] { -192, 78 }, new double[] { -168, 66 }, new double[] { -138, 62 }, new double[] { -108, 67 },
        new double[] { -86, 56 } };

    // The square of the battle south of the lake, in meters (see the plan).
    public static readonly double[][] Square = {
        new double[] { -9, -63 }, new double[] { 8, -61 }, new double[] { 22, -64 }, new double[] { 33, -62 },
        new double[] { 37, -74 }, new double[] { 33, -88 }, new double[] { 36, -97 }, new double[] { 20, -101 },
        new double[] { 2, -98 }, new double[] { -12, -95 }, new double[] { -10, -80 } };

    // The hills of the plan: { middle x, middle y, half width, half depth, height }, meters. They close the view on every
    // side: the north behind the lake, the east and the west behind the rivers, the south behind the square.
    static readonly double[][] Hills = {
        new double[] { -20, 185, 210, 45, 14 }, new double[] { 250, 60, 60, 110, 10 },
        new double[] { -235, 40, 45, 110, 8 }, new double[] { 20, -150, 200, 30, 6 } };

    public static List<LevelBuilder.Brush> Build()
    {
        List<LevelBuilder.Brush> brushes = new List<LevelBuilder.Brush>();
        LevelBuilder.TextureChooser sky = LevelBuilder.All(Sky);

        // The box of the sky: six slabs round everything, closing the level, so nothing leads into the void.
        brushes.Add(LevelBuilder.Box(Left, South, SkyBottom, Right, North, SkyBottom + 32, sky));
        brushes.Add(LevelBuilder.Box(Left, South, SkyTop - 32, Right, North, SkyTop, sky));
        brushes.Add(LevelBuilder.Box(Left, South, SkyBottom, Left + 32, North, SkyTop, sky));
        brushes.Add(LevelBuilder.Box(Right - 32, South, SkyBottom, Right, North, SkyTop, sky));
        brushes.Add(LevelBuilder.Box(Left, South, SkyBottom, Right, South + 32, SkyTop, sky));
        brushes.Add(LevelBuilder.Box(Left, North - 32, SkyBottom, Right, North, SkyTop, sky));

        // The slab of dark mud under everything (water and its reflections come in their branch), in four pieces round the
        // stair house of the crypt.
        LevelBuilder.TextureChooser bed = LevelBuilder.All(Mud);
        double x0 = Left + 32, y0 = South + 32, x1 = Right - 32, y1 = North - 32, z0 = SkyBottom + 32;
        brushes.Add(LevelBuilder.Box(x0, y0, z0, x1, StairSouth, BedSlabTop, bed));
        brushes.Add(LevelBuilder.Box(x0, StairNorth, z0, x1, y1, BedSlabTop, bed));
        brushes.Add(LevelBuilder.Box(x0, StairSouth, z0, StairLeft, StairNorth, BedSlabTop, bed));
        brushes.Add(LevelBuilder.Box(StairRight, StairSouth, z0, x1, StairNorth, BedSlabTop, bed));

        // Two triangles per square of the grid (see GridHeights). The square is cut along the diagonal whose ends differ
        // less in height: the other diagonal would fold the ground into a ridge or a trough across it.
        double[,] heights = GridHeights();
        int columns = heights.GetLength(0) - 1, rows = heights.GetLength(1) - 1;
        int count = 0;
        for (int i = 0; i < columns; i++)
            for (int j = 0; j < rows; j++)
            {
                LevelBuilder.Vec a = Corner(heights, i, j), b = Corner(heights, i + 1, j);
                LevelBuilder.Vec c = Corner(heights, i + 1, j + 1), d = Corner(heights, i, j + 1);
                bool alongAC = IsCutAlongAC(a.Z, b.Z, c.Z, d.Z);
                LevelBuilder.Vec[][] triangles = alongAC
                    ? new LevelBuilder.Vec[][] { new[] { a, b, c }, new[] { a, c, d } }
                    : new LevelBuilder.Vec[][] { new[] { a, b, d }, new[] { b, c, d } };
                foreach (LevelBuilder.Vec[] triangle in triangles)
                {
                    // Inside the island all round: its stone is there.
                    if (IsInside(Island, triangle[0]) && IsInside(Island, triangle[1]) && IsInside(Island, triangle[2]))
                        continue;
                    brushes.Add(GroundBrush(triangle[0], triangle[1], triangle[2]));
                    count++;
                }
            }
        Console.WriteLine("Terrain: " + columns + " x " + rows + " squares of the grid, " + count + " triangles");
        return brushes;
    }

    static LevelBuilder.Vec Corner(double[,] heights, int i, int j)
    {
        return new LevelBuilder.Vec(Left + i * Cell, South + j * Cell, heights[i, j]);
    }

    // The heights at the points of the grid, rounded to whole units (the map stays readable, and neighbouring triangles
    // meet exactly). Worked out once: the streets ask for them too.
    static double[,] gridHeights;
    static double[,] GridHeights()
    {
        if (gridHeights != null) return gridHeights;
        int columns = (int)Math.Round((Right - Left) / Cell), rows = (int)Math.Round((North - South) / Cell);
        gridHeights = new double[columns + 1, rows + 1];
        for (int i = 0; i <= columns; i++)
            for (int j = 0; j <= rows; j++)
                gridHeights[i, j] = Math.Round(Height(Left + i * Cell, South + j * Cell));
        return gridHeights;
    }

    // Which diagonal a square of the grid is cut along, by the heights of its corners a (i, j), b (i + 1, j),
    // c (i + 1, j + 1), d (i, j + 1): a to c, or b to d.
    static bool IsCutAlongAC(double a, double b, double c, double d)
    {
        return Math.Abs(a - c) <= Math.Abs(b - d);
    }

    // The height of the ground as it is built (map units): on the triangle of the grid under (x, y), not of the smooth
    // Height between the points. Whatever lies on the ground (the streets, see Streets.cs) takes its height from here, or
    // it would float over the triangles or sink into them.
    //
    //    d ______ c     (fx, fy): where (x, y) lies in its square, 0..1 from a; cut along a-c, the triangle a b c
    //     |    /|       holds the points with fx >= fy (below the diagonal), a c d the rest; on a triangle the height
    //     |  /  |       changes evenly along each axis of the square
    //     |/____|
    //    a      b
    public static double MeshHeight(double x, double y)
    {
        double[,] heights = GridHeights();
        int columns = heights.GetLength(0) - 1, rows = heights.GetLength(1) - 1;
        double gx = (x - Left) / Cell, gy = (y - South) / Cell;
        int i = Math.Max(0, Math.Min(columns - 1, (int)Math.Floor(gx)));
        int j = Math.Max(0, Math.Min(rows - 1, (int)Math.Floor(gy)));
        double fx = gx - i, fy = gy - j;
        double a = heights[i, j], b = heights[i + 1, j], c = heights[i + 1, j + 1], d = heights[i, j + 1];
        if (IsCutAlongAC(a, b, c, d))
            return fx >= fy ? a + (b - a) * fx + (c - b) * fy : a + (d - a) * fy + (c - d) * fx;
        return fx + fy <= 1 ? a + (b - a) * fx + (d - a) * fy : c + (d - c) * (1 - fx) + (b - c) * (1 - fy);
    }

    // The height of the ground at (x, y), map units (the piers stand on it too, see Shores.cs).
    public static double Height(double x, double y)
    {
        double xm = x / 32, ym = y / 32;

        // The land: the island level, waves (two sizes of noise: long swells 40 m across, a meter high, and bumps of 12 m,
        // a third of that), the hills. Each hill rises from its edge to its top as (1 - d^2)^2, d going from 1 at the edge
        // (the ellipse of the plan made a third larger, so the slopes are long) to 0 at the middle: flat at the top, flat
        // where it meets the land, steepest between.
        double waves = 32 * (1.0 * Noise(xm / 40, ym / 40) + 0.35 * Noise(xm / 12 + 17, ym / 12 + 5));
        double hills = 0;
        foreach (double[] hill in Hills)
        {
            double dx = (xm - hill[0]) / (hill[2] * 1.3), dy = (ym - hill[1]) / (hill[3] * 1.3);
            double d2 = dx * dx + dy * dy;
            if (d2 < 1) hills += 32 * hill[4] * (1 - d2) * (1 - d2);
        }

        // Round the square of the battle the land is flat: the waves and hills fade out from SquareMargin away to its edge.
        double flat = SmoothStep(0, SquareMargin, Math.Max(SignedDistance(Square, x, y), 0));
        double landHeight = Math.Max(Ground + (waves + hills) * flat, Water + 32);

        // Down to the edge of the water along the shores: the distance from the nearest water decides. The slope is
        // BankWidth wide, or wider where the land is high (a river through a hill), so it is never steeper than about
        // 35 degrees: a valley, not a cliff. The smooth step is steepest in its middle, 1.5 times its average slope, so
        // 2.2 units across for every unit down give at most 1.5 / 2.2 = 0.68 there (34 degrees).
        double toLake = SignedDistance(Lake, x, y);
        double toRiver = Math.Min(SignedDistance(RiverEast, x, y), SignedDistance(RiverWest, x, y));
        double toWater = Math.Min(toLake, toRiver);
        double bankWidth = Math.Max(BankWidth, (landHeight - Water) * 2.2);
        if (toWater > 0) return Water + (landHeight - Water) * SmoothStep(0, bankWidth, toWater);

        // In the water: down from the edge to the depth of the lake or the river (the deeper where they meet), with bumps
        // of half a meter, 6 m across.
        double depth = Math.Max(toLake < 0 ? LakeDepth * SmoothStep(0, DeepAfter, -toLake) : 0,
                                toRiver < 0 ? RiverDepth * SmoothStep(0, DeepAfter, -toRiver) : 0);
        double bump = 16 * Noise(xm / 6 + 41, ym / 6 + 3) * SmoothStep(0, DeepAfter, -toWater);
        double bedHeight = Water - depth + bump;

        // Up again into the shoal at the foot of the island: highest at the stone, down to the bed ShoalWidth away, its top
        // uneven (stones and heaps of mud, up to half a meter). Under the bridge and beside it no shoal: open water.
        double toStone = DistanceToRectangles(Island, x, y);
        double shoal = Water + ShoalHeight + 16 * Noise(xm / 3 + 7, ym / 3 + 29);
        double share = (1 - SmoothStep(0, ShoalWidth, toStone)) *
                       SmoothStep(ShoalFromBridge, ShoalWholeFromBridge, DistanceToRectangles(Bridge, x, y));
        return bedHeight + (shoal - bedHeight) * share;
    }

    // A brush of the ground: the triangle a, b, c (counter-clockwise or not) as its top, walls straight down from its
    // edges and a flat bottom a meter under its lowest corner. Its top takes its texture from above (see
    // LevelBuilder.Face.IsProjectedFromAbove), so it runs on from triangle to triangle: mud on the banks and wherever the
    // ground is steeper than 35 degrees, dead grass elsewhere.
    static LevelBuilder.Brush GroundBrush(LevelBuilder.Vec a, LevelBuilder.Vec b, LevelBuilder.Vec c)
    {
        LevelBuilder.Vec up = (b - a).Cross(c - a).Normalized();
        bool isBank = (a.Z + b.Z + c.Z) / 3 < Ground - 24 || Math.Abs(up.Z) < 0.82;
        double bottom = Math.Min(a.Z, Math.Min(b.Z, c.Z)) - 32;
        return LevelBuilder.TriangleColumn(a, b, c, bottom, isBank ? Mud : DeadGrass, NoDraw);
    }

    // --- Shapes and noise ---------------------------------------------------------------------------------------------

    // How far (x, y) (map units) is from the outline of a polygon of the plan (meters): positive outside, negative inside.
    static double SignedDistance(double[][] polygon, double x, double y)
    {
        double xm = x / 32, ym = y / 32, nearest = double.MaxValue;
        bool isInside = false;
        for (int i = 0, j = polygon.Length - 1; i < polygon.Length; j = i++)
        {
            double ax = polygon[j][0], ay = polygon[j][1], bx = polygon[i][0], by = polygon[i][1];

            // Inside if a ray to the east crosses the outline an odd number of times.
            if ((by > ym) != (ay > ym) && xm < (ax - bx) * (ym - by) / (ay - by) + bx) isInside = !isInside;

            // The nearest point of the edge: the foot of the perpendicular, kept between its ends.
            double ex = bx - ax, ey = by - ay, length2 = ex * ex + ey * ey;
            double t = length2 > 0 ? Math.Max(0, Math.Min(1, ((xm - ax) * ex + (ym - ay) * ey) / length2)) : 0;
            double dx = xm - (ax + ex * t), dy = ym - (ay + ey * t);
            nearest = Math.Min(nearest, Math.Sqrt(dx * dx + dy * dy));
        }
        return (isInside ? -nearest : nearest) * 32;
    }

    // How far (x, y) (map units) is from the water of the lake and the rivers: positive on land, negative in the water.
    public static double DistanceToWater(double x, double y)
    {
        return Math.Min(SignedDistance(Lake, x, y), Math.Min(SignedDistance(RiverEast, x, y), SignedDistance(RiverWest, x, y)));
    }

    // How far (x, y) is from the island and the bridge to the square (map units); 0 on them.
    public static double DistanceToIsland(double x, double y)
    {
        return Math.Min(DistanceToRectangles(Island, x, y), DistanceToRectangles(Bridge, x, y));
    }

    // How far (x, y) is from the outline of the square (map units): positive outside, negative inside.
    public static double DistanceToSquare(double x, double y)
    {
        return SignedDistance(Square, x, y);
    }

    // How far (x, y) is from the nearest of the rectangles { x0, y0, x1, y1 } (map units); 0 inside one.
    static double DistanceToRectangles(double[][] rectangles, double x, double y)
    {
        double nearest = double.MaxValue;
        foreach (double[] r in rectangles)
        {
            double dx = Math.Max(Math.Max(r[0] - x, x - r[2]), 0), dy = Math.Max(Math.Max(r[1] - y, y - r[3]), 0);
            nearest = Math.Min(nearest, Math.Sqrt(dx * dx + dy * dy));
        }
        return nearest;
    }

    static bool IsInside(double[][] rectangles, LevelBuilder.Vec point)
    {
        return DistanceToRectangles(rectangles, point.X, point.Y) == 0;
    }

    static double SmoothStep(double edge0, double edge1, double value)
    {
        double t = Math.Max(0, Math.Min(1, (value - edge0) / (edge1 - edge0)));
        return t * t * (3 - 2 * t);
    }

    // Value noise: a random number from -1 to 1 at every whole (x, y), smoothly blended between them. The same (x, y)
    // always gives the same number, so the town is the same every time it is built.
    static double Noise(double x, double y)
    {
        double ix = Math.Floor(x), iy = Math.Floor(y);
        double fx = SmoothStep(0, 1, x - ix), fy = SmoothStep(0, 1, y - iy);
        double bottom = Lerp(Random(ix, iy), Random(ix + 1, iy), fx);
        double top = Lerp(Random(ix, iy + 1), Random(ix + 1, iy + 1), fx);
        return Lerp(bottom, top, fy);
    }

    static double Lerp(double a, double b, double t) { return a + (b - a) * t; }

    // A random number from -1 to 1 for a whole (x, y): the fraction of a large sine (an old trick of shaders).
    static double Random(double x, double y)
    {
        double value = Math.Sin(x * 127.1 + y * 311.7) * 43758.5453;
        return (value - Math.Floor(value)) * 2 - 1;
    }

    public static void Run(string mapPath)
    {
        List<LevelBuilder.Brush> brushes = Build();
        Dictionary<string, string> properties = new Dictionary<string, string>();
        properties["_lightmap_scale"] = "8";
        Dictionary<string, string> world = new Dictionary<string, string>();
        world["_navmesh_bounds"] = NavMeshBounds;
        // The fine light probes (a probe every meter) only where the fights are, the same rectangle: elsewhere the coarse
        // ones (see Baking::BakeScene::fineProbeArea).
        world["_probe_area"] = NavMeshBounds;
        LevelBuilder.WriteLayer(mapPath, "Terrain", brushes, null, null, null, properties, world);
        Console.WriteLine("Terrain: " + brushes.Count + " brushes written");
    }
}
