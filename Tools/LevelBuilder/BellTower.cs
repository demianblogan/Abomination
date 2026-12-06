using System;
using System.Collections.Generic;

// The bell tower of Chapel.map (see ChapelExpansion.html and DESIGN.md): a square tower of stone, 6 x 6 m, against the
// south wall of the chapel at its west end: 3 m of the wall are shared (a closed door leads into the tower from the
// corner of the nave, see ChapelShell.cs), and the tower stands 2 m out west of the chapel, so the path along the west
// wall goes past it. A plinth, clasping buttresses at its free corners, string courses; above the roof of the chapel the
// belfry, open to every side through a pointed opening, with the bell hanging from its beam inside; a steep spire of
// shingles with an iron cross on top, about 29 m above the ground. Seen from outside only for now: behind the door the
// tower is solid, nothing is inside but the bell.
public static class BellTower
{
    const string Blocks = "Episode1/Wall_MossyBlocks";
    // The outside is of the same stone as the chapel (see ChapelShell.cs): sandstone ashlar on a plinth of dark stone.
    const string Sandstone = "Episode1/Wall_SandstoneAshlar";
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
        // in one plane where they meet; the shaft on it, its top the floor of the belfry (planks).
        brushes.Add(LevelBuilder.Box(Left - 16, South - 16, Ground, Right + 16, North, PlinthTop,
                                     LevelBuilder.All(DarkPlinth)));
        brushes.Add(LevelBuilder.Box(Left, South, PlinthTop, Right, North, BelfryBottom,
                                     n => n.Z > 0.5 ? Floorboards : Sandstone));

        // Clasping buttresses: square piers at the three free corners, 16 out of both faces, up to below the belfry.
        foreach (double[] corner in new double[][] {
                     new double[] { Left - 16, South - 16 }, new double[] { Right - 32, South - 16 },
                     new double[] { Left - 16, North - 48 } })
            brushes.Add(LevelBuilder.Box(corner[0], corner[1], PlinthTop, corner[0] + 48, corner[1] + 48, 384, sandstone));

        // String courses: a band of stone around the shaft halfway up, and a wider ledge under the belfry.
        brushes.Add(LevelBuilder.Box(Left - 8, South - 8, 256, Right + 8, North, 272, sandstone));
        brushes.Add(LevelBuilder.Box(Left - 16, South - 16, BelfryBottom - 16, Right + 16, North, BelfryBottom, sandstone));

        // The belfry: four walls with a pointed opening in the middle of each (3 m wide), no grates; stone inside too.
        // The south and north walls run the whole width, the west and east ones fit between them.
        Func<double, ChapelShell.Opening> opening = middle => new ChapelShell.Opening {
            Along0 = middle - 48, Along1 = middle + 48, Bottom = BelfryBottom + 32, Springing = BelfryBottom + 112, Steps = 2,
            HasGrate = false };
        Func<double, string> stone = z => Blocks;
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

    public static void Run(string mapPath)
    {
        List<LevelBuilder.Brush> brushes = Build();
        LevelBuilder.WriteLayer(mapPath, "Bell tower", brushes, null, null, null);
        Console.WriteLine("Bell tower: " + brushes.Count + " brushes written");
    }
}
