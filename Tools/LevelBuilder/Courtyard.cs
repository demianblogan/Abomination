using System;
using System.Collections.Generic;

// The courtyard of the chapel of Chapel.map (see Build/Plans/Courtyard.png): the chapel stands on an island of stone in
// the water, the player comes in through an open gate in a low parapet and walks a path of wet flagstones to the steps of
// the door. Wooden houses stand over the water around it; the sky closes everything. The things standing in the
// courtyard (a gallows, graves, dead trees, a plague cart...) come as models later; their places are in DESIGN.md.
public static class Courtyard
{
    const string Blocks = "Episode1/Wall_MossyBlocks";
    const string MossyFlagstone = "Episode1/Floor_MossyFlagstone";
    const string WetFlagstone = "Episode1/Floor_WetFlagstone";
    const string Mud = "Episode1/Floor_Mud";
    const string IronBand = "Episode1/Trim_IronBand";
    const string Planks = "Episode1/Wall_RottenPlanks";
    const string Shingles = "Episode1/Roof_Shingles";
    const string Clip = "Common/Clip";
    const string Sky = "Common/Sky";

    // The island: its ground (z -48, the outside of the chapel), its edges, the water around it, the box of the sky.
    const double Ground = -48, IslandLeft = -192, IslandRight = 960, IslandSouth = -704, IslandNorth = 1120;
    const double Water = -96, SkyLeft = -384, SkyRight = 1152, SkySouth = -880, SkyNorth = 1312, SkyBottom = -192,
                 SkyTop = 864;

    // The path from the gate to the steps, and the steps.
    const double PathLeft = 320, PathRight = 448, StepsLeft = 288, StepsRight = 480, StepsSouth = -176;

    public static List<LevelBuilder.Brush> Build()
    {
        List<LevelBuilder.Brush> brushes = new List<LevelBuilder.Brush>();
        LevelBuilder.TextureChooser blocks = LevelBuilder.All(Blocks), planks = LevelBuilder.All(Planks);
        LevelBuilder.TextureChooser iron = LevelBuilder.All(IronBand), sky = LevelBuilder.All(Sky);
        Func<string, LevelBuilder.TextureChooser> topOf = top => (n => n.Z > 0.5 ? top : Blocks);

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

        // The island: a base of stone, and its top in pieces: the path of wet flagstones, mossy flagstones around it, and
        // everything north of the steps (under the chapel too) in mossy flagstones.
        brushes.Add(LevelBuilder.Box(IslandLeft, IslandSouth, Water - 32, IslandRight, IslandNorth, Ground - 16, blocks));
        brushes.Add(LevelBuilder.Box(PathLeft, IslandSouth, Ground - 16, PathRight, StepsSouth, Ground, topOf(WetFlagstone)));
        brushes.Add(LevelBuilder.Box(IslandLeft, IslandSouth, Ground - 16, PathLeft, StepsSouth, Ground, topOf(MossyFlagstone)));
        brushes.Add(LevelBuilder.Box(PathRight, IslandSouth, Ground - 16, IslandRight, StepsSouth, Ground, topOf(MossyFlagstone)));
        brushes.Add(LevelBuilder.Box(IslandLeft, StepsSouth, Ground - 16, IslandRight, IslandNorth, Ground, topOf(MossyFlagstone)));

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
        double parapetTop = Ground + 32, postTop = Ground + 48;
        brushes.Add(LevelBuilder.Box(IslandLeft, IslandSouth, Ground, PathLeft - 8, IslandSouth + 32, parapetTop, blocks));
        brushes.Add(LevelBuilder.Box(PathRight + 8, IslandSouth, Ground, IslandRight, IslandSouth + 32, parapetTop, blocks));
        brushes.Add(LevelBuilder.Box(IslandLeft, IslandSouth + 32, Ground, IslandLeft + 32, IslandNorth, parapetTop, blocks));
        brushes.Add(LevelBuilder.Box(IslandRight - 32, IslandSouth + 32, Ground, IslandRight, IslandNorth, parapetTop, blocks));
        brushes.Add(LevelBuilder.Box(IslandLeft + 32, IslandNorth - 32, Ground, IslandRight - 32, IslandNorth, parapetTop, blocks));
        for (double x = IslandLeft; x <= IslandRight - 32; x += 128)
            if (x + 40 < PathLeft || x > PathRight)
                brushes.Add(LevelBuilder.Box(x - 4, IslandSouth - 4, Ground, x + 36, IslandSouth + 36, postTop, blocks));
        for (double y = IslandSouth + 128; y < IslandNorth; y += 128)
        {
            brushes.Add(LevelBuilder.Box(IslandLeft - 4, y - 4, Ground, IslandLeft + 36, y + 36, postTop, blocks));
            brushes.Add(LevelBuilder.Box(IslandRight - 36, y - 4, Ground, IslandRight + 4, y + 36, postTop, blocks));
        }

        // The gate: two rusty iron posts (4 m) and its two leaves standing open, bars between rails.
        brushes.Add(LevelBuilder.Box(PathLeft - 8, IslandSouth - 8, Ground, PathLeft + 8, IslandSouth + 40, Ground + 128, iron));
        brushes.Add(LevelBuilder.Box(PathRight - 8, IslandSouth - 8, Ground, PathRight + 8, IslandSouth + 40, Ground + 128, iron));
        foreach (double x in new double[] { PathLeft + 8, PathRight - 12 })
        {
            double y0 = IslandSouth + 40, y1 = IslandSouth + 104;
            brushes.Add(LevelBuilder.Box(x, y0, Ground + 8, x + 4, y1, Ground + 12, iron));
            brushes.Add(LevelBuilder.Box(x, y0, Ground + 92, x + 4, y1, Ground + 96, iron));
            for (double y = y0; y <= y1 - 4; y += 12)
                brushes.Add(LevelBuilder.Box(x, y, Ground, x + 4, y + 4, Ground + 108, iron));
        }

        // Wooden houses over the water around the island, on piles: their planks walls rise from the water, with a roof of
        // shingles; seen across the water and in the fog, they make the town around.
        foreach (double[] house in new double[][] {
                     new double[] { -352, -560, -256, -200, 224 }, new double[] { -352, -150, -280, 200, 288 },
                     new double[] { 1024, -500, 1120, -260, 256 }, new double[] { 1040, -200, 1120, 120, 192 },
                     new double[] { 96, -848, 288, -776, 224 }, new double[] { 512, -848, 736, -784, 288 } })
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

    // The entities of the courtyard: the start of the player at the gate, the braziers at the steps, the torches at the door
    // and the lanterns on the posts of the gate (see the boxes of their models in Abomination.fgd: an origin is the middle
    // of the model).
    public static List<Dictionary<string, string>> Entities()
    {
        return new List<Dictionary<string, string>> {
            LevelBuilder.Entity("info_player_start", 384, -600, Ground + 24, "angle", "90"),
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
