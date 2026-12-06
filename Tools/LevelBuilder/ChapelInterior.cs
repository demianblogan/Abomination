using System;
using System.Collections.Generic;

// The inside of the chapel of Chapel.map (see ChapelExpansion.html and DESIGN.md), inside the shell of ChapelShell.cs: the
// arena at the end of level 1-1. Four pairs of pillars carry the trusses of the roof and give cover; a wooden balcony runs
// along the whole west wall and joins a choir loft over the main door, the second tier of the arena, reached by two
// stairs: one along the east wall up to the loft, one across the nave up to the north end of the balcony. In the apse the
// altar stands on a platform of three steps. The passage to the crypt and the dog are still drawn by hand.
//
// Measures as in ChapelShell.cs: the nave inside is x 0..768, y 0..1280, its floor at z 0, the apse x 192..576 up to
// y 1536.
public static class ChapelInterior
{
    const string PillarBlocks = "Episode1/Pillar_MossyBlocks";
    const string PillarFlagstone = "Episode1/Pillar_WetFlagstone";
    const string WetFlagstone = "Episode1/Floor_WetFlagstone";
    const string Niches = "Episode1/Wall_GothicNiches";
    const string Planks = "Episode1/Wall_RottenPlanks";
    const string Floorboards = "Episode1/Floor_RottenPlanks";
    const string Clip = "Common/Clip";

    // The pillars: their middles, in two rows along the nave.
    static readonly double[] PillarXs = { 224, 544 };
    static readonly double[] PillarYs = { 288, 544, 800, 1056 };

    // The balcony along the west wall (x 0..BalconyEdge) and the choir loft along the south wall (y 0..LoftEdge): their
    // floor of planks from BalconyBottom to BalconyTop, a railing RailingHeight high along their edges.
    const double BalconyEdge = 160, LoftEdge = 160, BalconyBottom = 112, BalconyTop = 128, RailingHeight = 32;

    // The stairs: 8 steps of 16 up and 32 deep, each 96 wide (3 m). The south one along the east wall rises south to
    // the edge of the loft; the north one across the nave rises west to the edge of the balcony.
    const double StepRise = 16, StepRun = 32, StairWidth = 96;
    const int StepCount = 8;
    const double NorthStairSouth = 1120, NorthStairNorth = NorthStairSouth + 80;

    // The apse and the altar: the platform fills the apse at the height of three steps, the steps reach into the nave.
    const double ApseLeft = 192, ApseRight = 576, Length = 1280, ApseNorth = 1536;
    const double PlatformTop = 48, PlatformSouth = Length + 64;

    // An octagon around (x, y), as a polygon for a prism along z: half its width across the flat sides, and the corners
    // cut where |dx| + |dy| reaches cut.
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
        LevelBuilder.TextureChooser planks = LevelBuilder.All(Planks), clip = LevelBuilder.All(Clip);
        LevelBuilder.TextureChooser boards = n => n.Z > 0.5 ? Floorboards : Planks;
        LevelBuilder.TextureChooser wet = LevelBuilder.All(WetFlagstone);

        // The pillars: an octagonal base and capital (2.5 m across) and a thinner octagonal shaft (2 m) between them,
        // from the floor up to the tie beams of the trusses at z 320.
        foreach (double x in PillarXs)
            foreach (double y in PillarYs)
            {
                brushes.Add(LevelBuilder.Prism('z', Octagon(x, y, 40, 60), 0, 24, LevelBuilder.All(PillarFlagstone)));
                brushes.Add(LevelBuilder.Prism('z', Octagon(x, y, 32, 48), 24, 296, LevelBuilder.All(PillarBlocks)));
                brushes.Add(LevelBuilder.Prism('z', Octagon(x, y, 40, 60), 296, 320, LevelBuilder.All(PillarFlagstone)));
            }

        // The choir loft over the main door (the whole width) and the balcony along the west wall, one floor of planks.
        brushes.Add(LevelBuilder.Box(0, 0, BalconyBottom, 768, LoftEdge, BalconyTop, boards));
        brushes.Add(LevelBuilder.Box(0, LoftEdge, BalconyBottom, BalconyEdge, Length, BalconyTop, boards));

        // Posts of 16 x 16 under their edges, down to the floor, clear of the way from the main door (x 352..416).
        foreach (double x in new double[] { BalconyEdge - 16, 272, 480, 768 - StairWidth - 16 })
            brushes.Add(LevelBuilder.Box(x, LoftEdge - 16, 0, x + 16, LoftEdge, BalconyBottom, planks));
        foreach (double y in new double[] { 400, 656, 912, 1216 })
            brushes.Add(LevelBuilder.Box(BalconyEdge - 16, y, 0, BalconyEdge, y + 16, BalconyBottom, planks));

        // The railings, open where the stairs come up.
        double railingTop = BalconyTop + RailingHeight;
        brushes.Add(LevelBuilder.Box(BalconyEdge - 8, LoftEdge - 8, BalconyTop, 768 - StairWidth, LoftEdge, railingTop,
                                     planks));
        brushes.Add(LevelBuilder.Box(BalconyEdge - 8, LoftEdge, BalconyTop, BalconyEdge, NorthStairSouth, railingTop, planks));
        brushes.Add(LevelBuilder.Box(BalconyEdge - 8, NorthStairNorth, BalconyTop, BalconyEdge, Length, railingTop, planks));

        // The south stair along the east wall: step k (1..8) is 16 k high, the highest one against the edge of the loft.
        // A ramp of clip over it (see World::IsClipBrush) through the front edges of the steps, from one step before the
        // first, so characters walk up smoothly.
        double stairLeft = 768 - StairWidth, stairFoot = LoftEdge + StepCount * StepRun;
        for (int k = 1; k <= StepCount; k++)
            brushes.Add(LevelBuilder.Box(stairLeft, stairFoot - k * StepRun, 0, 768, stairFoot - (k - 1) * StepRun,
                                         k * StepRise, boards));
        brushes.Add(LevelBuilder.Prism('x', new double[] {
            stairFoot + StepRun, 0, LoftEdge + StepRun, BalconyTop, LoftEdge + StepRun, 0 }, stairLeft, 768, clip));

        // The north stair across the nave, rising west to the edge of the balcony, between the last pillar and the altar.
        stairFoot = BalconyEdge + StepCount * StepRun;
        for (int k = 1; k <= StepCount; k++)
            brushes.Add(LevelBuilder.Box(stairFoot - k * StepRun, NorthStairSouth, 0, stairFoot - (k - 1) * StepRun,
                                         NorthStairNorth, k * StepRise, boards));
        brushes.Add(LevelBuilder.Prism('y', new double[] {
            stairFoot + StepRun, 0, BalconyEdge + StepRun, BalconyTop, BalconyEdge + StepRun, 0 },
            NorthStairSouth, NorthStairNorth, clip));

        // The altar platform: it fills the apse, three steps of 16 lead up to it from the nave through the arch, under a
        // ramp of clip. On it the altar, a block of stone with niches.
        brushes.Add(LevelBuilder.Box(ApseLeft, PlatformSouth, 0, ApseRight, ApseNorth, PlatformTop, wet));
        for (int k = 1; k <= 3; k++)
            brushes.Add(LevelBuilder.Box(ApseLeft, PlatformSouth - (4 - k) * StepRun, 0, ApseRight, PlatformSouth,
                                         k * StepRise, wet));
        brushes.Add(LevelBuilder.Prism('x', new double[] {
            PlatformSouth - 4 * StepRun, 0, PlatformSouth - StepRun, PlatformTop, PlatformSouth - StepRun, 0 },
            ApseLeft, ApseRight, clip));
        brushes.Add(LevelBuilder.Box(320, AltarSouth, PlatformTop, 448, AltarSouth + 48, PlatformTop + 48,
                                     LevelBuilder.All(Niches)));

        return brushes;
    }

    // Where the altar stands on the platform (its south side), and the top of it.
    const double AltarSouth = 1440, AltarTop = PlatformTop + 48;

    // The light sources inside (see the boxes of their models in Abomination.fgd: an origin is the middle of the model):
    // torches on the pillars of the first and the third pair, facing the middle of the nave; two braziers in the middle
    // of the nave; two lanterns hanging under the edge of the balcony; candles on the altar.
    public static List<Dictionary<string, string>> Entities()
    {
        List<Dictionary<string, string>> entities = new List<Dictionary<string, string>>();
        foreach (double y in new double[] { PillarYs[0], PillarYs[2] })
        {
            entities.Add(LevelBuilder.Entity("torch", PillarXs[0] + 36.8, y, 73.1, "angle", "345"));
            entities.Add(LevelBuilder.Entity("torch", PillarXs[1] - 36.8, y, 70.9, "angle", "165"));
        }
        entities.Add(LevelBuilder.Entity("brazier", 370.2, 386.2, 18.9));
        entities.Add(LevelBuilder.Entity("brazier", 370.2, 565.8, 18.9));
        entities.Add(LevelBuilder.Entity("lantern", 156.6, 484.6, 106.1));
        entities.Add(LevelBuilder.Entity("lantern", 156.6, 587.4, 106.1));
        foreach (double[] candles in new double[][] {
                     new double[] { 347.8, 20.2 }, new double[] { 356.2, 20.2 }, new double[] { 388.2, 36.2 },
                     new double[] { 420.2, 20.2 } })
            entities.Add(LevelBuilder.Entity("candles", candles[0], AltarSouth + candles[1], AltarTop + 4.1));
        return entities;
    }

    // Which brushes of the world drawn by hand the interior replaces: everything that lay inside the nave (the pillars,
    // the altar and its steps, the balcony, the stairs and their clip). The passage to the crypt lies outside the east
    // wall and stays.
    public static bool IsReplaced(double minX, double maxX, double minY, double maxY, double minZ, double maxZ,
                                  HashSet<string> textures)
    {
        return minX >= -2 && maxX <= 770 && minY >= -2 && maxY <= Length + 2 && minZ >= -2 && maxZ <= 330;
    }

    // Light sources placed by hand (in no layer) that the interior replaces: all of them were inside the chapel.
    static bool IsReplacedEntity(string className)
    {
        return className == "torch" || className == "brazier" || className == "lantern" || className == "candles";
    }

    public static void Run(string mapPath)
    {
        List<LevelBuilder.Brush> brushes = Build();
        int removed = LevelBuilder.WriteLayer(mapPath, "Chapel interior", brushes, IsReplaced, Entities(), IsReplacedEntity);
        Console.WriteLine("Chapel interior: " + brushes.Count + " brushes and " + Entities().Count + " entities written, " +
                          removed + " brushes and entities drawn by hand replaced");
    }
}
