using System;
using System.Collections.Generic;

// The props of Chapel.map made of brushes (see DESIGN.md): what stands in the chapel, in the courtyard and in the
// graveyard, as cover on the ways of the player. Brushes cast baked shadows; what brushes cannot make (dead trees, the
// cart, barrels, the cage of the gallows) comes later as models.
//
//   - The chapel: two blocks of pews along the aisle (some overturned, one broken), two coffins before the altar, crates
//     under the balcony.
//   - The courtyard west of the path, south of the bell tower: the gallows on a platform with steps, a well with a roof
//     and a windlass, a woodpile, bodies in sacks, a stack of straw, a broken wooden fence along the parapet; crates.
//   - The graveyard: a fresh grave in front of the mausoleum, a heap of earth with a shovel in it, boards and a coffin.
public static class Props
{
    const string Boards = "Episode1/Wood_WeatheredBoards";
    const string Crate = "Episode1/Crate_Rotten";
    const string Limestone = "Episode1/Stone_Limestone";
    const string RustyIron = "Episode1/Metal_RustyIron";
    const string Sackcloth = "Episode1/Cloth_Sackcloth";
    const string Straw = "Episode1/Floor_Straw";
    const string Earth = "Episode1/Floor_GraveEarth";
    const string Mud = "Episode1/Floor_Mud";
    const string Shingles = "Episode1/Roof_Shingles";
    const string Clip = "Common/Clip";

    // The floor of the chapel and the ground outside.
    const double Floor = 0, Ground = -48;

    static readonly LevelBuilder.TextureChooser boards = LevelBuilder.All(Boards);

    // A pew of boards from x0 to x1, 20 deep along y (y0..y0 + 20) and 40 high. Who sits on it faces the altar in the
    // north, so the back stands behind him on the south edge (depth 0..4) and the seat (height 14..18) reaches north in
    // front of it; an end board closes each end. A part is given by its depth d along y from y0 (0 at the south edge)
    // and its height h above the floor.
    //   - tipped: fallen over backwards onto its back: turned 90 degrees about its south bottom edge, so a part at depth
    //     d and height h now lies at y = y0 - h (south of where the pew stood) and z = floor + d. Example: the top of the
    //     back (d 0..4, h 40) ends up at y0 - 40, lying flat at z floor..floor + 4.
    //   - broken: the east end board is gone, and the seat and the back end 20 units short of it.
    static void AddPew(List<LevelBuilder.Brush> brushes, double x0, double x1, double y0, double floor, bool tipped,
                       bool broken)
    {
        Action<double, double, double, double, double, double> part = (px0, px1, d0, d1, h0, h1) =>
            brushes.Add(tipped
                ? LevelBuilder.Box(px0, y0 - h1, floor + d0, px1, y0 - h0, floor + d1, boards)
                : LevelBuilder.Box(px0, y0 + d0, floor + h0, px1, y0 + d1, floor + h1, boards));
        double inner1 = broken ? x1 - 24 : x1 - 4;
        part(x0 + 4, inner1, 0, 4, 14, 40);
        part(x0 + 4, inner1, 4, 20, 14, 18);
        part(x0, x0 + 4, 0, 20, 0, 40);
        if (!broken) part(x1 - 4, x1, 0, 20, 0, 40);
    }

    // A coffin of boards lying along y from y0 (its head) to y0 + 64, its middle at x: six-sided seen from above, widest
    // at the shoulders, a lid on it a little askew.
    static void AddCoffin(List<LevelBuilder.Brush> brushes, double x, double y0, double floor)
    {
        Func<double, double, double[]> outline = (shiftX, shiftY) => new double[] {
            x - 8 + shiftX, y0 + shiftY, x + 8 + shiftX, y0 + shiftY, x + 12 + shiftX, y0 + 16 + shiftY,
            x + 7 + shiftX, y0 + 64 + shiftY, x - 7 + shiftX, y0 + 64 + shiftY, x - 12 + shiftX, y0 + 16 + shiftY };
        brushes.Add(LevelBuilder.Prism('z', outline(0, 0), floor, floor + 14, boards));
        brushes.Add(LevelBuilder.Prism('z', outline(3, 4), floor + 14, floor + 17, boards));
    }

    // A crate of 32 units (1 m) with its corner at (x0, y0, z0): the crate texture (64 pixels) at scale 0.5, shifted so
    // every face shows the whole crate: u counts from the low corner of its face, v from the top (see
    // LevelBuilder.TextureAxes: side faces have U along y or x and V down; the top U along x and V along -y).
    static void AddCrate(List<LevelBuilder.Brush> brushes, double x0, double y0, double z0)
    {
        LevelBuilder.Brush crate = LevelBuilder.Box(x0, y0, z0, x0 + 32, y0 + 32, z0 + 32, LevelBuilder.All(Crate));
        foreach (LevelBuilder.Face face in crate.Faces)
        {
            face.ScaleU = face.ScaleV = 0.5;
            bool isTopOrBottom = Math.Abs(face.Normal.Z) > 0.5, facesX = Math.Abs(face.Normal.X) > 0.5;
            face.OffsetU = -(facesX ? y0 : x0) / 0.5;
            face.OffsetV = isTopOrBottom ? (y0 + 32) / 0.5 : (z0 + 32) / 0.5;
        }
        brushes.Add(crate);
    }

    // A log or a body in a sack: an octagonal prism lying along x from x0 to x1, its axis at (y, z), half its width half.
    static LevelBuilder.Brush Lying(double x0, double x1, double y, double z, double half, string texture)
    {
        double side = half * 0.42;
        return LevelBuilder.Prism('x', new double[] {
            y + half, z + side, y + side, z + half, y - side, z + half, y - half, z + side,
            y - half, z - side, y - side, z - half, y + side, z - half, y + half, z - side }, x0, x1,
            LevelBuilder.All(texture));
    }

    public static List<LevelBuilder.Brush> Build()
    {
        List<LevelBuilder.Brush> brushes = new List<LevelBuilder.Brush>();
        LevelBuilder.TextureChooser limestone = LevelBuilder.All(Limestone), iron = LevelBuilder.All(RustyIron);

        // --- The chapel -------------------------------------------------------------------------------------------------

        // The pews: 7 rows every 4 m (y 224..992), in two blocks between the pillars (their bases end at x 264 and start at
        // x 504) and an aisle of 2.5 m (x 344..424, where the braziers stand). Every way between them is wide enough for
        // a dog: the navmesh keeps 0.9 m from every wall (NavMesh.h, agentRadius), so a way needs 1.8 m (58 units).
        //   - between two rows: 128 - 20 = 108 units (3.4 m), 68 (2.1 m) behind a pew that fell over backwards;
        //   - the side aisles between the walls (x 32, 736) and the pillars: 152 units (4.75 m).
        // The west block has no pew where the dog stands (x 284, y 868); two pews lie overturned, one is broken.
        int row = 0;
        for (double y = 224; y <= 992; y += 128, row++)
        {
            if (Math.Abs(y + 10 - 868) > 48) AddPew(brushes, 272, 344, y, Floor, row == 2, false);
            AddPew(brushes, 424, 496, y, Floor, row == 4, row == 5);
        }

        // Two coffins before the steps of the altar, east of the north stair.
        AddCoffin(brushes, 600, 1124, Floor);
        AddCoffin(brushes, 648, 1132, Floor);

        // Under the balcony: crates, two of them stacked, and a broken pew lying on its back.
        AddCrate(brushes, 32, 448, Floor);
        AddCrate(brushes, 32, 480, Floor);
        AddCrate(brushes, 32, 464, Floor + 32);
        AddCrate(brushes, 64, 736, Floor);
        AddPew(brushes, 40, 112, 960, Floor, true, true);

        // --- The courtyard, west of the path ----------------------------------------------------------------------------

        // The gallows: a platform of boards 1.5 m high (x -96..32, y -560..-464) on corner posts, three steps up on its
        // east side under a ramp of clip, an upright and an arm with a brace, a rope hanging from the arm (the cage comes
        // as a model).
        double deck = Ground + 48;
        brushes.Add(LevelBuilder.Box(-96, -560, deck - 8, 32, -464, deck, boards));
        foreach (double x in new double[] { -96, 24 })
            foreach (double y in new double[] { -560, -472 })
                brushes.Add(LevelBuilder.Box(x, y, Ground, x + 8, y + 8, deck - 8, boards));
        for (int k = 1; k <= 3; k++)
            brushes.Add(LevelBuilder.Box(32, -536, Ground, 32 + (4 - k) * 16, -488, Ground + k * 16, boards));
        brushes.Add(LevelBuilder.Prism('y', new double[] { 96, Ground, 32, deck, 32, Ground }, -536, -488,
                                       LevelBuilder.All(Clip)));
        double armZ = deck + 128;
        brushes.Add(LevelBuilder.Box(-72, -520, deck, -60, -508, armZ + 12, boards));
        brushes.Add(LevelBuilder.Box(-72, -520, armZ, 8, -508, armZ + 12, boards));
        brushes.Add(LevelBuilder.Beam('y', -66, armZ - 40, -26, armZ + 2, 8, -518, -510, boards));
        brushes.Add(LevelBuilder.Box(-6, -515, armZ - 40, -2, -511, armZ, LevelBuilder.All(Straw)));

        // The well: a square of limestone 1 m high round a shaft of dark water, two posts and a little gabled roof of
        // shingles over it, a windlass (an octagonal roller with a crank) between the posts, a bucket on the rim.
        double wellX = -160, wellY = -400, rim = Ground + 28;
        brushes.Add(LevelBuilder.Box(wellX - 32, wellY - 32, Ground, wellX + 32, wellY - 20, rim, limestone));
        brushes.Add(LevelBuilder.Box(wellX - 32, wellY + 20, Ground, wellX + 32, wellY + 32, rim, limestone));
        brushes.Add(LevelBuilder.Box(wellX - 32, wellY - 20, Ground, wellX - 20, wellY + 20, rim, limestone));
        brushes.Add(LevelBuilder.Box(wellX + 20, wellY - 20, Ground, wellX + 32, wellY + 20, rim, limestone));
        brushes.Add(LevelBuilder.Box(wellX - 20, wellY - 20, Ground, wellX + 20, wellY + 20, Ground + 4,
                                     n => n.Z > 0.5 ? Mud : Limestone));
        foreach (double x in new double[] { wellX - 32, wellX + 26 })
            brushes.Add(LevelBuilder.Box(x, wellY - 3, rim, x + 6, wellY + 3, rim + 72, boards));
        brushes.Add(LevelBuilder.Prism('x', new double[] {
            wellY - 6, rim + 46, wellY - 2, rim + 42, wellY + 2, rim + 42, wellY + 6, rim + 46,
            wellY + 6, rim + 50, wellY + 2, rim + 54, wellY - 2, rim + 54, wellY - 6, rim + 50 }, wellX - 26, wellX + 26,
            boards));
        brushes.Add(LevelBuilder.Box(wellX + 32, wellY - 2, rim + 48, wellX + 36, wellY + 2, rim + 60, iron));
        brushes.Add(LevelBuilder.Prism('x', new double[] {
            wellY - 44, rim + 72, wellY + 44, rim + 72, wellY, rim + 100 }, wellX - 40, wellX + 40,
            n => n.Z > 0.3 ? Shingles : Boards));
        brushes.Add(LevelBuilder.Box(wellX + 22, wellY + 22, rim, wellX + 34, wellY + 34, rim + 12, boards));

        // The woodpile against the west parapet: logs of 2 m in three layers.
        for (int layer = 0; layer < 3; layer++)
            for (int log = 0; log < 3 - layer; log++)
                brushes.Add(Lying(-272, -208, -232 + log * 16 + layer * 8, Ground + 8 + layer * 14, 8, Boards));

        // Bodies in sacks lying south of the bell tower, one across the others.
        brushes.Add(Lying(-88, -32, -262, Ground + 9, 9, Sackcloth));
        brushes.Add(Lying(-24, 32, -266, Ground + 9, 9, Sackcloth));
        brushes.Add(Lying(-56, 0, -264, Ground + 26, 9, Sackcloth));

        // A stack of straw in the south-west corner, and a broken fence of boards along the west parapet: posts every 2 m,
        // two rails, one post leaning, rails missing in two gaps.
        brushes.Add(LevelBuilder.Box(-272, -656, Ground, -208, -592, Ground + 24, LevelBuilder.All(Straw)));
        brushes.Add(LevelBuilder.Pyramid(-276, -660, -204, -588, Ground + 24, Ground + 60, LevelBuilder.All(Straw)));
        for (int post = 0; post < 5; post++)
        {
            double y = -560 + post * 64;
            if (post == 3)
                brushes.Add(LevelBuilder.Beam('y', -274, Ground, -262, Ground + 36, 6, y, y + 6, boards));
            else
                brushes.Add(LevelBuilder.Box(-277, y, Ground, -271, y + 6, Ground + 40, boards));
            if (post < 4 && post != 1 && post != 3)
                foreach (double z in new double[] { Ground + 14, Ground + 30 })
                    brushes.Add(LevelBuilder.Box(-276, y + 6, z, -272, y + 64, z + 6, boards));
        }

        // Crates where DESIGN.md puts them: by the courtyard wall and east of the path.
        AddCrate(brushes, 224, -640, Ground);
        AddCrate(brushes, 608, -288, Ground);
        AddCrate(brushes, 608, -256, Ground);

        // --- The graveyard ----------------------------------------------------------------------------------------------

        // A fresh grave on the square before the mausoleum: two boards laid over the pit, the heap of its earth beside it
        // with a shovel stuck in it, and the coffin waiting.
        brushes.Add(LevelBuilder.Box(1200, 1500, Ground, 1264, 1508, Ground + 2, boards));
        brushes.Add(LevelBuilder.Box(1200, 1524, Ground, 1264, 1532, Ground + 2, boards));
        brushes.Add(LevelBuilder.Prism('x', new double[] {
            1544, Ground, 1576, Ground, 1568, Ground + 18, 1552, Ground + 18 }, 1196, 1268, LevelBuilder.All(Earth)));
        brushes.Add(LevelBuilder.Box(1230, 1559, Ground + 10, 1234, 1563, Ground + 52, boards));
        brushes.Add(LevelBuilder.Box(1226, 1557, Ground + 4, 1238, 1565, Ground + 18, iron));
        AddCoffin(brushes, 1320, 1488, Ground);

        return brushes;
    }

    public static void Run(string mapPath)
    {
        List<LevelBuilder.Brush> brushes = Build();
        LevelBuilder.WriteLayer(mapPath, "Props", brushes, null, null, null);
        Console.WriteLine("Props: " + brushes.Count + " brushes written");
    }
}
