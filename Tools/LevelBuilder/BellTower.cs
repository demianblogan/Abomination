using System;
using System.Collections.Generic;

// The bell tower of Chapel.map (see ChapelExpansion.html and DESIGN.md): a square tower of stone, 6 x 6 m, against the
// south wall of the chapel at its west end: 3 m of the wall are shared (a closed door leads into the tower from the
// corner of the nave, see ChapelShell.cs), and the tower stands 2 m out west of the chapel, so the path along the west
// wall goes past it. A plinth, clasping buttresses at its free corners, string courses; above the roof of the chapel the
// belfry, open to every side through a pointed opening, with the bell hanging from its beam inside; a steep spire of
// shingles with an iron cross on top, about 29 m above the ground. Seen from outside only for now: behind the door the
// shaft is hollow and dark behind its narrow windows (two on every free side of both storeys); nothing is inside but
// the bell.
public static class BellTower
{
    const string Blocks = "Episode1/Wall_MossyBlocks";
    // The outside is of the same stone as the chapel (see ChapelShell.cs): sandstone ashlar, weathered low down, on a
    // plinth of dark stone.
    const string Sandstone = "Episode1/Wall_SandstoneAshlar";
    const string Weathered = "Episode1/Wall_WeatheredAshlar";
    const string DarkPlinth = "Episode1/Stone_DarkPlinth";
    const string IronBand = "Episode1/Trim_IronBand";
    const string Planks = "Episode1/Wall_RottenPlanks";
    const string Floorboards = "Episode1/Floor_RottenPlanks";
    const string Shingles = "Episode1/Roof_Shingles";

    // The tower: x Left..Right, y South..North (its north side against the south wall of the chapel, y -32), from the
    // ground; the shaft up to BelfryBottom, the belfry up to BelfryTop, the spire up to Apex. The roof of the chapel runs
    // into the shaft (its top at the east side of the tower is at z 424), so the ledge under the belfry starts above it.
    const double Left = -96, Right = 96, South = -224, North = -32, Ground = -48;
    const double PlinthTop = 48, BelfryBottom = 448, BelfryTop = 608, Apex = 880, Wall = 32;
    const double MiddleX = (Left + Right) / 2, MiddleY = (South + North) / 2;

    // An octagon around (x, y) for a prism along z (as the pillars of ChapelInterior.cs): half its width across the flat
    // sides, and the corners cut where |dx| + |dy| reaches cut.
    static double[] Octagon(double x, double y, double half, double cut)
    {
        double side = cut - half;
        return new double[] {
            x + half, y + side, x + side, y + half, x - side, y + half, x - half, y + side,
            x - half, y - side, x - side, y - half, x + side, y - half, x + half, y - side };
    }

    public static List<LevelBuilder.Brush> Build()
    {
        List<LevelBuilder.Brush> brushes = new List<LevelBuilder.Brush>();
        LevelBuilder.TextureChooser sandstone = LevelBuilder.All(Sandstone), planks = LevelBuilder.All(Planks);
        LevelBuilder.TextureChooser iron = LevelBuilder.All(IronBand);

        // The plinth, 16 out on the free sides and higher than the plinth of the chapel (z 32), so their tops never lie
        // in one plane where they meet.
        brushes.Add(LevelBuilder.Box(Left - 16, South - 16, Ground, Right + 16, North, PlinthTop,
                                     LevelBuilder.All(DarkPlinth)));

        // The shaft: four walls on the plinth up to the ledge under the belfry, hollow, so its two storeys can have
        // windows (dark inside: nothing is in the tower yet). The north wall stands against the south wall of the
        // chapel and has none. Each free side (south, west, east) has two narrow windows on every storey: 24 wide,
        // straight up 80 and one step of 16 (6 in on both sides), with a sill of stone and an upright bar of iron in the
        // middle. They keep clear of the buttresses (which take the first 48 of every corner, see below): on the south
        // side x -64..64 is free, the windows at x -32 and 32; on the west and the east y -192..-80, at y -164 and -108.
        // The lower storey's windows from z 112 to 208, the upper one's from 320 to 416: between them the middle string
        // course (256..272) runs through the tower as the floor of the upper storey.
        double[] storeys = { 112, 320 };
        Func<double[], List<ChapelShell.Opening>> windows = middles =>
        {
            List<ChapelShell.Opening> result = new List<ChapelShell.Opening>();
            foreach (double bottom in storeys)
                foreach (double middle in middles)
                    result.Add(new ChapelShell.Opening { Along0 = middle - 12, Along1 = middle + 12, Bottom = bottom,
                                                         Springing = bottom + 80, Steps = 1, HasGrate = false });
            return result;
        };
        double[] alongX = { -32, 32 }, alongY = { -164, -108 };
        double shaftTop = BelfryBottom - 16;
        Func<double, string> stone = z => Blocks;
        ChapelShell.AddWall(brushes, true, South, South + Wall, Left, Right, PlinthTop, shaftTop, +1, windows(alongX), stone);
        ChapelShell.AddWall(brushes, true, North - Wall, North, Left, Right, PlinthTop, shaftTop, -1,
                            new List<ChapelShell.Opening>(), stone);
        ChapelShell.AddWall(brushes, false, Left, Left + Wall, South + Wall, North - Wall, PlinthTop, shaftTop, +1,
                            windows(alongY), stone);
        ChapelShell.AddWall(brushes, false, Right - Wall, Right, South + Wall, North - Wall, PlinthTop, shaftTop, -1,
                            windows(alongY), stone);
        // Sills (8 out of the outer face, 4 high, 4 wider than the window on each side) and bars (4 x 4, in the middle
        // of the wall, up to the top of the window: its middle is not narrowed by the step).
        foreach (double bottom in storeys)
        {
            foreach (double x in alongX)
            {
                brushes.Add(LevelBuilder.Box(x - 16, South - 8, bottom - 4, x + 16, South, bottom, sandstone));
                brushes.Add(LevelBuilder.Box(x - 2, South + 14, bottom, x + 2, South + 18, bottom + 96, iron));
            }
            foreach (double y in alongY)
            {
                brushes.Add(LevelBuilder.Box(Left - 8, y - 16, bottom - 4, Left, y + 16, bottom, sandstone));
                brushes.Add(LevelBuilder.Box(Left + 14, y - 2, bottom, Left + 18, y + 2, bottom + 96, iron));
                brushes.Add(LevelBuilder.Box(Right, y - 16, bottom - 4, Right + 8, y + 16, bottom, sandstone));
                brushes.Add(LevelBuilder.Box(Right - 18, y - 2, bottom, Right - 14, y + 2, bottom + 96, iron));
            }
        }

        // Clasping buttresses: at the two free corners of the south side an L of stone 16 thick round the corner, 48 along
        // both faces, up to below the belfry; at the north-west corner (against the chapel) only the strip on the west
        // face. They stand outside the walls only: square piers reaching 32 into the walls had faces in the planes of the
        // inner faces of the shaft and of the outer face of its north wall, and flickered there. Weathered up to
        // OutsideWeatheredTop like the walls.
        Action<double, double, double, double> pier = (x0, y0, x1, y1) =>
        {
            brushes.Add(LevelBuilder.Box(x0, y0, PlinthTop, x1, y1, ChapelShell.OutsideWeatheredTop,
                                         LevelBuilder.All(Weathered)));
            brushes.Add(LevelBuilder.Box(x0, y0, ChapelShell.OutsideWeatheredTop, x1, y1, 384, sandstone));
        };
        pier(Left - 16, South - 16, Left, South + 32);
        pier(Left, South - 16, Left + 32, South);
        pier(Right, South - 16, Right + 16, South + 32);
        pier(Right - 32, South - 16, Right, South);
        pier(Left - 16, North - 64, Left, North);

        // String courses: a band of stone around the shaft halfway up (through the hollow shaft: the floor of the upper
        // storey), and a wider ledge under the belfry (its roof). The floor of the belfry is a layer of planks on the
        // ledge, between the walls of the belfry: 4 thick, so its top is not in the plane of the top of the ledge round
        // the outside (one brush of the ledge under the floor of planks made both faces lie at z 448, and flicker).
        // Both reach into the wall of the chapel (to North + 8 and + 16), so their north ends west of the chapel are not
        // in the plane of the north face of the shaft.
        brushes.Add(LevelBuilder.Box(Left - 8, South - 8, 256, Right + 8, North + 8, 272, sandstone));
        brushes.Add(LevelBuilder.Box(Left - 16, South - 16, BelfryBottom - 16, Right + 16, North + 16, BelfryBottom,
                                     sandstone));
        brushes.Add(LevelBuilder.Box(Left + Wall, South + Wall, BelfryBottom, Right - Wall, North - Wall, BelfryBottom + 4,
                                     n => n.Z > 0.5 ? Floorboards : Planks));

        // The belfry: four walls with a pointed opening in the middle of each (3 m wide), no grates; stone inside too.
        // The south and north walls run the whole width, the west and east ones fit between them.
        Func<double, ChapelShell.Opening> opening = middle => new ChapelShell.Opening {
            Along0 = middle - 48, Along1 = middle + 48, Bottom = BelfryBottom + 32, Springing = BelfryBottom + 112, Steps = 2,
            HasGrate = false };
        ChapelShell.AddWall(brushes, true, South, South + Wall, Left, Right, BelfryBottom, BelfryTop, +1,
                            new List<ChapelShell.Opening> { opening(MiddleX) }, stone);
        ChapelShell.AddWall(brushes, true, North - Wall, North, Left, Right, BelfryBottom, BelfryTop, -1,
                            new List<ChapelShell.Opening> { opening(MiddleX) }, stone);
        ChapelShell.AddWall(brushes, false, Left, Left + Wall, South + Wall, North - Wall, BelfryBottom, BelfryTop, +1,
                            new List<ChapelShell.Opening> { opening(MiddleY) }, stone);
        ChapelShell.AddWall(brushes, false, Right - Wall, Right, South + Wall, North - Wall, BelfryBottom, BelfryTop, -1,
                            new List<ChapelShell.Opening> { opening(MiddleY) }, stone);

        // The bell: a beam of wood from the west wall to the east one, and under it the bell of rusty iron in three
        // octagons, narrow at the crown, wide at the lip.
        double beamBottom = BelfryTop - 48;
        brushes.Add(LevelBuilder.Box(Left + Wall, MiddleY - 8, beamBottom, Right - Wall, MiddleY + 8, beamBottom + 16,
                                     planks));
        brushes.Add(LevelBuilder.Prism('z', Octagon(MiddleX, MiddleY, 8, 12), beamBottom - 16, beamBottom, iron));
        brushes.Add(LevelBuilder.Prism('z', Octagon(MiddleX, MiddleY, 20, 28), beamBottom - 56, beamBottom - 16, iron));
        brushes.Add(LevelBuilder.Prism('z', Octagon(MiddleX, MiddleY, 28, 40), beamBottom - 72, beamBottom - 56, iron));

        // The spire: a steep pyramid of shingles (planks under it), overhanging the belfry by 16 on every side, and an
        // iron cross on its point.
        brushes.Add(LevelBuilder.Pyramid(Left - 16, South - 16, Right + 16, North + 16, BelfryTop, Apex,
                                         n => n.Z > 0 ? Shingles : Planks));
        brushes.Add(LevelBuilder.Box(MiddleX - 4, MiddleY - 4, Apex - 16, MiddleX + 4, MiddleY + 4, Apex + 64, iron));
        brushes.Add(LevelBuilder.Box(MiddleX - 20, MiddleY - 4, Apex + 32, MiddleX + 20, MiddleY + 4, Apex + 40, iron));

        return brushes;
    }

    // The light of the belfry: a lantern standing in each of its four openings, on the wall under the opening (its top
    // at BelfryBottom + 32), in the middle of the wall's thickness (a lantern's origin is the middle of its model, 5.9
    // above its foot). They light the bell from all sides and show the belfry from afar.
    public static List<Dictionary<string, string>> Entities()
    {
        double z = BelfryBottom + 32 + 5.9;
        return new List<Dictionary<string, string>> {
            LevelBuilder.Entity("lantern", MiddleX, South + Wall / 2, z),
            LevelBuilder.Entity("lantern", MiddleX, North - Wall / 2, z),
            LevelBuilder.Entity("lantern", Left + Wall / 2, MiddleY, z),
            LevelBuilder.Entity("lantern", Right - Wall / 2, MiddleY, z),
        };
    }

    public static void Run(string mapPath)
    {
        List<LevelBuilder.Brush> brushes = Build();
        LevelBuilder.WriteLayer(mapPath, "Bell tower", brushes, null, Entities(), null);
        Console.WriteLine("Bell tower: " + brushes.Count + " brushes and " + Entities().Count + " entities written");
    }
}
