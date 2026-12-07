using System;
using System.Collections.Generic;

// The inside of the chapel of Chapel.map (see ChapelExpansion.html and DESIGN.md), inside the shell of ChapelShell.cs: the
// arena at the end of level 1-1. Four pairs of pillars carry the trusses of the roof and give cover; a wooden balcony runs
// along the whole west wall and joins a choir loft over the main door, the second tier of the arena, reached by two
// stairs: one along the east wall up to the loft, one across the nave up to the north end of the balcony. In the apse the
// altar stands on a platform of three steps. The dog is still drawn by hand.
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
    // floor of planks from BalconyBottom to BalconyTop, a railing RailingHeight high along their edges. The railing is
    // low enough to jump over and high enough not to walk over:
    //   - a jump rises jumpSpeed^2 / (2 gravity) = 270^2 / (2 * 800) = 45.6 units (CharacterMovement.h), 21.6 above it;
    //   - a step is at most 18 units (stepHeight; the navmesh climbs as much, NavMesh.h agentClimb), 6 below it, so
    //     neither the player nor a dog walks over it, and a dog never paths down over it.
    const double BalconyEdge = 160, LoftEdge = 160, BalconyBottom = 112, BalconyTop = 128, RailingHeight = 24;

    // A railing of boards along x (along 'x') or y (along 'y') from from to to, its middle line at across, standing on
    // floor: a plank along the floor, balusters (thin square bars, 3 units, every 12) under a handrail 6 wide on top,
    // and posts of 8 at both ends and every 128 between them, rising 4 above the handrail. The gaps between the
    // balusters (9 units, 0.28 m) let shots through but are far too narrow for a dog: the navmesh closes them.
    static void AddRailing(List<LevelBuilder.Brush> brushes, char along, double from, double to, double across,
                           double floor, LevelBuilder.TextureChooser texture)
    {
        // A box from a0 to a1 along the railing and c0 to c1 across it, from z0 to z1.
        Action<double, double, double, double, double, double> box = (a0, a1, c0, c1, z0, z1) =>
            brushes.Add(along == 'x' ? LevelBuilder.Box(a0, c0, z0, a1, c1, z1, texture)
                                     : LevelBuilder.Box(c0, a0, z0, c1, a1, z1, texture));
        double top = floor + RailingHeight;
        box(from, to, across - 2, across + 2, floor, floor + 4);
        box(from, to, across - 3, across + 3, top - 4, top);

        List<double> posts = new List<double>();
        for (double a = from; a < to - 64; a += 128) posts.Add(a);
        posts.Add(to - 8);
        foreach (double a in posts) box(a, a + 8, across - 4, across + 4, floor, top + 4);
        for (int p = 0; p + 1 < posts.Count; p++)
            for (double a = posts[p] + 8 + 9; a + 3 <= posts[p + 1] - 6; a += 12)
                box(a, a + 3, across - 1.5, across + 1.5, floor + 4, top - 4);
    }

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

        // The railings along the edges, their middle line 4 inside the edge, open where the stairs come up: the loft from
        // its corner with the balcony to the south stair, the balcony up to the north stair and beyond it.
        AddRailing(brushes, 'x', BalconyEdge - 8, 768 - StairWidth, LoftEdge - 4, BalconyTop, planks);
        AddRailing(brushes, 'y', LoftEdge, NorthStairSouth, BalconyEdge - 4, BalconyTop, planks);
        AddRailing(brushes, 'y', NorthStairNorth, Length, BalconyEdge - 4, BalconyTop, planks);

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

    // The light sources inside (see the boxes of their models in Abomination.fgd: an origin is the middle of the model,
    // so a model standing on something has its origin half its height above it, and one hanging on a wall half its
    // depth out from it). The lights of the balcony and the loft stand with their props (see Props.cs).
    //   - Torches on the pillars, on the flat face of the shaft towards the middle of the nave (the shaft is an octagon
    //     whose flat faces are 32 from the middle of the pillar; a torch is 9.6 deep, so its origin is 32 + 4.8 out),
    //     2.5 m up. Those of the first and the third pair burn, those of the second and the fourth are out: the nave
    //     is lit unevenly, and the dark between the pools of light is where a fight can hide.
    //   - Three groups of candles on the altar, its south edge (12 in from it), the only light of the apse: seen from
    //     the door down the whole length of the nave.
    public static List<Dictionary<string, string>> Entities()
    {
        List<Dictionary<string, string>> entities = new List<Dictionary<string, string>>();
        for (int pair = 0; pair < PillarYs.Length; pair++)
        {
            string flags = pair % 2 == 0 ? "0" : "1";
            entities.Add(LevelBuilder.Entity("torch", PillarXs[0] + 36.8, PillarYs[pair], 80, "angle", "0",
                                             "spawnflags", flags));
            entities.Add(LevelBuilder.Entity("torch", PillarXs[1] - 36.8, PillarYs[pair], 80, "angle", "180",
                                             "spawnflags", flags));
        }
        foreach (double x in new double[] { 344, 384, 424 })
            entities.Add(LevelBuilder.Entity("candles", x, AltarSouth + 12, AltarTop + 4.1));
        // The stair of the crypt (see ChapelShell.AddCryptStair): a torch on the east wall over the landing (its inside
        // at x 960), facing back west up the first flight, and one on the wall between the flights over the second
        // flight (its south face at y 608), facing south, so the door at the bottom is seen.
        entities.Add(LevelBuilder.Entity("torch", 960 - 4.8, 704, 0, "angle", "180"));
        entities.Add(LevelBuilder.Entity("torch", 864, 608 - 4.8, -32, "angle", "270"));
        return entities;
    }

    // Which brushes of the world drawn by hand the interior replaces: everything that lay inside the nave (the pillars,
    // the altar and its steps, the balcony, the stairs and their clip). The stair of the crypt outside the east wall is
    // built by ChapelShell.cs.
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
