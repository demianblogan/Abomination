using System;
using System.Collections.Generic;

// The courtyard of the chapel of Chapel.map (see Build/Plans/Courtyard.png and ChapelExpansion.html, and DESIGN.md): the
// chapel stands on an island of stone in the water. The player starts on a wooden dock, walks a causeway to an open gate
// in a low parapet and a path of wet flagstones to the steps of the door. The island reaches around the chapel: a
// graveyard east of it and behind its apse, a narrow path along its west wall. Wooden houses stand over the water around
// it; the sky closes everything. The things standing in the courtyard (a gallows, graves, dead trees, a plague cart...)
// come later; their places are in DESIGN.md.
public static class Courtyard
{
    const string Blocks = "Episode1/Wall_MossyBlocks";
    const string MossyFlagstone = "Episode1/Floor_MossyFlagstone";
    const string WetFlagstone = "Episode1/Floor_WetFlagstone";
    const string Mud = "Episode1/Floor_Mud";
    const string Cobblestones = "Episode1/Floor_Cobblestones";
    const string DeadGrass = "Episode1/Floor_DeadGrass";
    const string Gravel = "Episode1/Floor_Gravel";
    const string GraveEarth = "Episode1/Floor_GraveEarth";
    const string IronBand = "Episode1/Trim_IronBand";
    const string Planks = "Episode1/Wall_RottenPlanks";
    const string Floorboards = "Episode1/Floor_RottenPlanks";
    const string Shingles = "Episode1/Roof_Shingles";
    const string Clip = "Common/Clip";
    const string Sky = "Common/Sky";

    // The island: its ground (z -48, the outside of the chapel), its edges, the water around it, the box of the sky.
    // The island is the courtyard south of the chapel (x IslandLeft..CourtyardRight, y IslandSouth..StepsSouth) and
    // everything north of it, wider to the east (x IslandLeft..IslandRight, y StepsSouth..IslandNorth): an L seen from
    // above, 55 x 81 m.
    const double Ground = -48, IslandLeft = -320, CourtyardRight = 960, IslandRight = 1440, IslandSouth = -704,
                 IslandNorth = 1888;
    const double Water = -96, SkyLeft = -1696, SkyRight = 2656, SkySouth = -2400, SkyNorth = 3104, SkyBottom = -192,
                 SkyTop = 1024;

    // The path from the gate to the steps (6 m, as wide as the steps), and the steps.
    const double PathLeft = 288, PathRight = 480, StepsLeft = 288, StepsRight = 480, StepsSouth = -176;

    // The square of cobblestones on both sides of the path before the steps (SquareWidth wide on each side, from
    // SquareSouth to the steps), and the mossy flagstones around the chapel (x ApronLeft..ApronRight, up to ApronNorth).
    const double SquareWidth = 128, SquareSouth = -400, ApronLeft = -96, ApronRight = 832, ApronNorth = 1600;

    // The causeway from the dock to the gate (as wide as the path), its curbs, and the dock where the player starts.
    const double CausewaySouth = -1216, CurbWidth = 16, DockLeft = 192, DockRight = 576, DockSouth = -1344;

    public static List<LevelBuilder.Brush> Build()
    {
        List<LevelBuilder.Brush> brushes = new List<LevelBuilder.Brush>();
        LevelBuilder.TextureChooser blocks = LevelBuilder.All(Blocks), planks = LevelBuilder.All(Planks);
        LevelBuilder.TextureChooser iron = LevelBuilder.All(IronBand), sky = LevelBuilder.All(Sky);
        Func<string, LevelBuilder.TextureChooser> topOf = top => (n => n.Z > 0.5 ? top : Blocks);
        Action<double, double, double, double, string> ground = (x0, y0, x1, y1, top) =>
            brushes.Add(LevelBuilder.Box(x0, y0, Ground - 16, x1, y1, Ground, topOf(top)));

        // The box of the sky: six slabs around everything, closing the level, so nothing leads into the void.
        brushes.Add(LevelBuilder.Box(SkyLeft, SkySouth, SkyBottom, SkyRight, SkyNorth, SkyBottom + 32, sky));
        brushes.Add(LevelBuilder.Box(SkyLeft, SkySouth, SkyTop - 32, SkyRight, SkyNorth, SkyTop, sky));
        brushes.Add(LevelBuilder.Box(SkyLeft, SkySouth, SkyBottom, SkyLeft + 32, SkyNorth, SkyTop, sky));
        brushes.Add(LevelBuilder.Box(SkyRight - 32, SkySouth, SkyBottom, SkyRight, SkyNorth, SkyTop, sky));
        brushes.Add(LevelBuilder.Box(SkyLeft, SkySouth, SkyBottom, SkyRight, SkySouth + 32, SkyTop, sky));
        brushes.Add(LevelBuilder.Box(SkyLeft, SkyNorth - 32, SkyBottom, SkyRight, SkyNorth, SkyTop, sky));

        // The water: for now a bed of dark mud a step below the island (water and its reflections come in their branch).
        brushes.Add(LevelBuilder.Box(SkyLeft + 32, SkySouth + 32, SkyBottom + 32, SkyRight - 32, SkyNorth - 32, Water,
                                     topOf(Mud)));

        // The island: a base of stone in two boxes (the courtyard and the part north of it), and its top in pieces that
        // never overlap (each a slab of its own ground). Not mud: mud is the bed of the lake, the island must not look like
        // water.
        brushes.Add(LevelBuilder.Box(IslandLeft, IslandSouth, Water - 32, CourtyardRight, StepsSouth, Ground - 16, blocks));
        brushes.Add(LevelBuilder.Box(IslandLeft, StepsSouth, Water - 32, IslandRight, IslandNorth, Ground - 16, blocks));

        // The courtyard: the path of wet flagstones from the gate to the steps, a square of cobblestones on both sides of
        // it before the steps, dead grass everywhere else.
        ground(PathLeft, IslandSouth, PathRight, StepsSouth, WetFlagstone);
        foreach (double[] side in new double[][] {
                     new double[] { PathLeft - SquareWidth, PathLeft }, new double[] { PathRight, PathRight + SquareWidth } })
        {
            ground(side[0], SquareSouth, side[1], StepsSouth, Cobblestones);
            ground(side[0], IslandSouth, side[1], SquareSouth, DeadGrass);
        }
        ground(IslandLeft, IslandSouth, PathLeft - SquareWidth, StepsSouth, DeadGrass);
        ground(PathRight + SquareWidth, IslandSouth, CourtyardRight, StepsSouth, DeadGrass);

        // North of the courtyard, in bands along y. Along the chapel: the west path of gravel, mossy flagstones around the
        // chapel (under it too), then the graveyard (see Graveyard.cs): dead grass south of its fence, grave earth inside,
        // the alley of gravel from the gate north, and the path of gravel from the side door to the alley.
        double fenceY = -16, alleyLeft = 1056, alleyRight = 1152, sidePathSouth = 880, sidePathNorth = 976;
        ground(IslandLeft, StepsSouth, ApronLeft, ApronNorth, Gravel);
        ground(ApronLeft, StepsSouth, ApronRight, ApronNorth, MossyFlagstone);
        ground(alleyLeft, StepsSouth, alleyRight, ApronNorth, Gravel);
        ground(ApronRight, StepsSouth, alleyLeft, fenceY, DeadGrass);
        ground(alleyRight, StepsSouth, IslandRight, fenceY, DeadGrass);
        ground(ApronRight, fenceY, alleyLeft, sidePathSouth, GraveEarth);
        ground(ApronRight, sidePathSouth, alleyLeft, sidePathNorth, Gravel);
        ground(ApronRight, sidePathNorth, alleyLeft, ApronNorth, GraveEarth);
        ground(alleyRight, fenceY, IslandRight, ApronNorth, GraveEarth);

        // Behind the apse: the west path goes on in gravel round the apse into the alley (the loop round the chapel), the
        // square of the mausoleum in grave earth, dead grass north of it all, grave earth under the row of graves along
        // the north parapet.
        double loopNorth = ApronNorth + 96, northRowSouth = 1760, northRowNorth = 1824;
        ground(IslandLeft, ApronNorth, alleyRight, loopNorth, Gravel);
        ground(alleyRight, ApronNorth, IslandRight, loopNorth, GraveEarth);
        ground(IslandLeft, loopNorth, IslandRight, northRowSouth, DeadGrass);
        ground(IslandLeft, northRowSouth, -240, northRowNorth, DeadGrass);
        ground(-240, northRowSouth, 1136, northRowNorth, GraveEarth);
        ground(1136, northRowSouth, IslandRight, northRowNorth, DeadGrass);
        ground(IslandLeft, northRowNorth, IslandRight, IslandNorth, DeadGrass);

        // The causeway: a dam of stone from the dock to the gate, wet flagstones on top, a low curb of blocks along both
        // edges (32 high: the player sees over it, the posts with chains come later).
        brushes.Add(LevelBuilder.Box(PathLeft, CausewaySouth, Water - 32, PathRight, IslandSouth, Ground - 16, blocks));
        ground(PathLeft, CausewaySouth, PathRight, IslandSouth, WetFlagstone);
        brushes.Add(LevelBuilder.Box(PathLeft - CurbWidth, CausewaySouth, Water - 32, PathLeft, IslandSouth, Ground + 32,
                                     blocks));
        brushes.Add(LevelBuilder.Box(PathRight, CausewaySouth, Water - 32, PathRight + CurbWidth, IslandSouth, Ground + 32,
                                     blocks));
        // Posts along the curbs every 4 m, as on the parapet: lanterns stand on some of them.
        for (double y = CausewaySouth + 64; y < IslandSouth - 32; y += 128)
        {
            brushes.Add(LevelBuilder.Box(PathLeft - CurbWidth - 8, y - 16, Ground, PathLeft + 8, y + 16, Ground + 64, blocks));
            brushes.Add(LevelBuilder.Box(PathRight - 8, y - 16, Ground, PathRight + CurbWidth + 8, y + 16, Ground + 64,
                                         blocks));
        }

        // The dock: floorboards on four thick piles, level with the causeway.
        brushes.Add(LevelBuilder.Box(DockLeft, DockSouth, Ground - 16, DockRight, CausewaySouth, Ground,
                                     n => n.Z > 0.5 ? Floorboards : Planks));
        foreach (double x in new double[] { DockLeft + 8, DockRight - 32 })
            foreach (double y in new double[] { DockSouth + 8, CausewaySouth - 32 })
                brushes.Add(LevelBuilder.Box(x, y, Water - 32, x + 24, y + 24, Ground - 16, planks));

        // The steps up to the door: a landing level with the floor of the chapel (z 0), and two steps of 16 down to the
        // ground; the landing reaches into the gap of the plinth in the doorway. A ramp of clip over them, so characters
        // walk up smoothly (see World::IsClipBrush).
        brushes.Add(LevelBuilder.Box(StepsLeft, -112, Ground, StepsRight, -48, 0, topOf(WetFlagstone)));
        brushes.Add(LevelBuilder.Box(352, -48, Ground, 416, -32, 0, topOf(WetFlagstone)));
        brushes.Add(LevelBuilder.Box(StepsLeft, -144, Ground, StepsRight, -112, -16, topOf(WetFlagstone)));
        brushes.Add(LevelBuilder.Box(StepsLeft, StepsSouth, Ground, StepsRight, -144, -32, topOf(WetFlagstone)));
        brushes.Add(LevelBuilder.Prism('x', new double[] { StepsSouth, Ground, -112, 0, -48, 0, -48, Ground },
                                       StepsLeft, StepsRight, LevelBuilder.All(Clip)));

        // The parapet: a low wall (1 m) along the edges of the island, open at the gate, with posts every 4 m.
        // The island is an L, so the parapet has six sides: the south (with the gate), the east of the courtyard, the step
        // east along the south of the graveyard, the east, the north and the west.
        double parapetTop = Ground + 32, postTop = Ground + 48;
        Action<double, double, double, double> wall = (x0, y0, x1, y1) =>
            brushes.Add(LevelBuilder.Box(x0, y0, Ground, x1, y1, parapetTop, blocks));
        Action<double, double> post = (x, y) =>
            brushes.Add(LevelBuilder.Box(x - 4, y - 4, Ground, x + 36, y + 36, postTop, blocks));
        wall(IslandLeft, IslandSouth, PathLeft - 8, IslandSouth + 32);
        wall(PathRight + 8, IslandSouth, CourtyardRight, IslandSouth + 32);
        wall(CourtyardRight - 32, IslandSouth + 32, CourtyardRight, StepsSouth);
        wall(CourtyardRight - 32, StepsSouth, IslandRight, StepsSouth + 32);
        wall(IslandRight - 32, StepsSouth + 32, IslandRight, IslandNorth);
        wall(IslandLeft + 32, IslandNorth - 32, IslandRight - 32, IslandNorth);
        wall(IslandLeft, IslandSouth + 32, IslandLeft + 32, IslandNorth);
        for (double x = IslandLeft; x <= CourtyardRight - 32; x += 128)
            if (x + 40 < PathLeft || x > PathRight)
                post(x, IslandSouth);
        for (double x = CourtyardRight - 32 + 128; x <= IslandRight - 32; x += 128)
            post(x, StepsSouth);
        for (double x = IslandLeft + 128; x < IslandRight - 32; x += 128)
            post(x, IslandNorth - 32);
        for (double y = IslandSouth + 128; y < StepsSouth; y += 128)
            post(CourtyardRight - 32, y);
        for (double y = StepsSouth; y < IslandNorth; y += 128)
            post(IslandRight - 32, y);
        for (double y = IslandSouth + 128; y < IslandNorth; y += 128)
            post(IslandLeft, y);

        // The gate: two rusty iron posts (4 m) and its two leaves standing open, bars between rails; closed, the two leaves
        // would meet in the middle of the passage.
        brushes.Add(LevelBuilder.Box(PathLeft - 8, IslandSouth - 8, Ground, PathLeft + 8, IslandSouth + 40, Ground + 128, iron));
        brushes.Add(LevelBuilder.Box(PathRight - 8, IslandSouth - 8, Ground, PathRight + 8, IslandSouth + 40, Ground + 128, iron));
        foreach (double x in new double[] { PathLeft + 8, PathRight - 12 })
        {
            double y0 = IslandSouth + 40, y1 = y0 + (PathRight - PathLeft - 16) / 2;
            brushes.Add(LevelBuilder.Box(x, y0, Ground + 8, x + 4, y1, Ground + 12, iron));
            brushes.Add(LevelBuilder.Box(x, y0, Ground + 92, x + 4, y1, Ground + 96, iron));
            for (double y = y0; y <= y1 - 4; y += 12)
                brushes.Add(LevelBuilder.Box(x, y, Ground, x + 4, y + 4, Ground + 108, iron));
        }

        // Wooden houses of the village on piles along the shores of the lake, 25-35 m from the island: their plank walls
        // rise from the water, with a roof of shingles; across the water and in the fog they are only silhouettes.
        // { x0, y0, x1, y1, height }: rows to the west, east, north and south; behind the dock the lake stays open.
        foreach (double[] house in new double[][] {
                     new double[] { -1440, -1440, -1248, -1056, 256 }, new double[] { -1408, -704, -1216, -256, 224 },
                     new double[] { -1440, 128, -1280, 640, 288 }, new double[] { -1408, 960, -1216, 1408, 256 },
                     new double[] { -1440, 1760, -1248, 2208, 224 }, new double[] { 2176, -1312, 2368, -928, 224 },
                     new double[] { 2208, -448, 2368, 128, 256 }, new double[] { 2176, 512, 2368, 1024, 288 },
                     new double[] { 2208, 1408, 2400, 1856, 224 }, new double[] { 2176, 2240, 2368, 2624, 256 },
                     new double[] { -768, 2720, -320, 2848, 256 }, new double[] { 64, 2752, 576, 2880, 288 },
                     new double[] { 896, 2720, 1344, 2864, 224 }, new double[] { 1664, 2752, 1920, 2880, 256 },
                     new double[] { -640, -2112, -192, -1952, 224 }, new double[] { 960, -2144, 1408, -1984, 288 },
                     new double[] { 1536, -2112, 1856, -1952, 256 } })
        {
            double x0 = house[0], y0 = house[1], x1 = house[2], y1 = house[3], height = house[4];
            brushes.Add(LevelBuilder.Box(x0, y0, Water - 64, x1, y1, height, planks));
            // A roof along the longer side, its ridge over the middle.
            bool alongY = (y1 - y0) >= (x1 - x0);
            double half = alongY ? (x1 - x0) / 2 + 16 : (y1 - y0) / 2 + 16, rise = half * 0.9;
            LevelBuilder.TextureChooser roof = n => n.Z > 0.3 ? Shingles : Planks;
            if (alongY)
            {
                double mid = (x0 + x1) / 2;
                brushes.Add(LevelBuilder.Prism('y', new double[] { mid - half, height, mid + half, height, mid, height + rise },
                                               y0 - 16, y1 + 16, roof));
            }
            else
            {
                double mid = (y0 + y1) / 2;
                brushes.Add(LevelBuilder.Prism('x', new double[] { mid - half, height, mid + half, height, mid, height + rise },
                                               x0 - 16, x1 + 16, roof));
            }
        }

        return brushes;
    }

    // The entities of the courtyard: the start of the player on the dock, facing the causeway, the braziers at the steps,
    // the torches at the door and the lanterns on the posts of the gate (see the boxes of their models in Abomination.fgd:
    // an origin is the middle of the model).
    public static List<Dictionary<string, string>> Entities()
    {
        return new List<Dictionary<string, string>> {
            LevelBuilder.Entity("info_player_start", 384, DockSouth + 64, Ground + 24, "angle", "90"),
            LevelBuilder.Entity("brazier", 240, -208, Ground + 18.9),
            LevelBuilder.Entity("brazier", 528, -208, Ground + 18.9),
            LevelBuilder.Entity("torch", 320, -37, 112, "angle", "270"),
            LevelBuilder.Entity("torch", 448, -37, 112, "angle", "270"),
            LevelBuilder.Entity("lantern", PathLeft, IslandSouth + 16, Ground + 128 + 5.9),
            LevelBuilder.Entity("lantern", PathRight, IslandSouth + 16, Ground + 128 + 5.9),
        };
    }

    public static void Run(string mapPath)
    {
        List<LevelBuilder.Brush> brushes = Build();
        // The player starts in the courtyard now: the start drawn by hand inside the chapel goes.
        int removed = LevelBuilder.WriteLayer(mapPath, "Courtyard", brushes, null, Entities(), c => c == "info_player_start");
        Console.WriteLine("Courtyard: " + brushes.Count + " brushes and " + Entities().Count + " entities written, " + removed +
                          " entities replaced");
    }
}
