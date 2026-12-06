using System;
using System.Collections.Generic;

// The props of Chapel.map made of brushes (see DESIGN.md): what stands in the chapel, in the courtyard and in the
// graveyard, as cover on the ways of the player. Brushes cast baked shadows; what brushes cannot make (dead trees, the
// cart, barrels, the cage of the gallows) comes later as models.
//
//   - The chapel: two blocks of pews along the aisle (some overturned, one broken), two coffins before the altar, crates
//     under the balcony; on the balcony and the choir loft sacks, bodies, crates, tools, coffins and the ruined organ.
//   - The courtyard west of the path, south of the bell tower: the gallows on a platform with steps, a well with a roof
//     and a windlass, a woodpile, bodies in sacks, a stack of straw, a broken wooden fence along the parapet; crates.
//   - The courtyard east of the path: a plague pyre on a patch of ash, a shelter of canvas with cots for the sick, a
//     broken cart, a heap of rubble, a wayside cross.
//   - The graveyard: a fresh grave in front of the mausoleum, a heap of earth with a shovel in it, boards and a coffin.
public static class Props
{
    const string Boards = "Episode1/Wood_WeatheredBoards";
    const string Limestone = "Episode1/Stone_Limestone";
    const string RustyIron = "Episode1/Metal_RustyIron";
    const string Sackcloth = "Episode1/Cloth_Sackcloth";
    const string Straw = "Episode1/Floor_Straw";
    const string Earth = "Episode1/Floor_GraveEarth";
    const string Mud = "Episode1/Floor_Mud";
    const string Shingles = "Episode1/Roof_Shingles";
    const string Clip = "Common/Clip";
    const string Charred = "Episode1/Wood_Charred";
    const string AshEmbers = "Episode1/Floor_AshEmbers";
    const string DarkBeams = "Episode1/Wood_DarkBeams";
    const string Canvas = "Episode1/Cloth_FadedCanvas";
    const string Rubble = "Episode1/Floor_Rubble";
    const string Sandstone = "Episode1/Wall_SandstoneAshlar";
    const string DarkPlinth = "Episode1/Stone_DarkPlinth";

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
    //   - broken: the east end board is gone, the seat and the back end 20 units short of it, and with nothing under
    //     them at that end they have sunk to the floor: still held by the west end board at x0 + 4, they slope down to
    //     the broken end, everything there 14 lower (the bottom of the seat, 14 high, reaches the floor). Each is a
    //     prism along y through its outline in x and z, a parallelogram: the seat (14..18 at the west end) goes to
    //     0..4 at the broken end, the back (14..40) to 0..26. A broken pew that fell over keeps its parts flat.
    static void AddPew(List<LevelBuilder.Brush> brushes, double x0, double x1, double y0, double floor, bool tipped,
                       bool broken)
    {
        Action<double, double, double, double, double, double> part = (px0, px1, d0, d1, h0, h1) =>
            brushes.Add(tipped
                ? LevelBuilder.Box(px0, y0 - h1, floor + d0, px1, y0 - h0, floor + d1, boards)
                : LevelBuilder.Box(px0, y0 + d0, floor + h0, px1, y0 + d1, floor + h1, boards));
        double inner1 = broken ? x1 - 24 : x1 - 4;
        if (broken && !tipped)
        {
            // A board sloping from heights h0..h1 at the west end to 14 lower at the broken end, from depth d0 to d1.
            Action<double, double, double, double> sunk = (d0, d1, h0, h1) =>
                brushes.Add(LevelBuilder.Prism('y', new double[] {
                    x0 + 4, floor + h0, x0 + 4, floor + h1, inner1, floor + h1 - 14, inner1, floor + h0 - 14 },
                    y0 + d0, y0 + d1, boards));
            sunk(0, 4, 14, 40);
            sunk(4, 20, 14, 18);
        }
        else
        {
            part(x0 + 4, inner1, 0, 4, 14, 40);
            part(x0 + 4, inner1, 4, 20, 14, 18);
        }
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

    // A crate of 32 units (1 m) with its corner at (x0, y0, z0), made of weathered boards: a box of boards set 1 unit
    // in, and a frame of battens 4 thick along its twelve edges (four upright corner posts, and eight battens between
    // them round the top and the bottom), so the frame stands out of the boards and casts a thin baked shadow on them.
    static void AddCrate(List<LevelBuilder.Brush> brushes, double x0, double y0, double z0)
    {
        double x1 = x0 + 32, y1 = y0 + 32, z1 = z0 + 32;
        brushes.Add(LevelBuilder.Box(x0 + 1, y0 + 1, z0 + 1, x1 - 1, y1 - 1, z1 - 1, boards));
        foreach (double x in new double[] { x0, x1 - 4 })
            foreach (double y in new double[] { y0, y1 - 4 })
                brushes.Add(LevelBuilder.Box(x, y, z0, x + 4, y + 4, z1, boards));
        foreach (double z in new double[] { z0, z1 - 4 })
        {
            foreach (double y in new double[] { y0, y1 - 4 })
                brushes.Add(LevelBuilder.Box(x0 + 4, y, z, x1 - 4, y + 4, z + 4, boards));
            foreach (double x in new double[] { x0, x1 - 4 })
                brushes.Add(LevelBuilder.Box(x, y0 + 4, z, x + 4, y1 - 4, z + 4, boards));
        }
    }

    // The section of a log or a body in a sack: an octagon around (a, b), half its width half, for a prism along an axis.
    static double[] RoundSection(double a, double b, double half)
    {
        double side = half * 0.42;
        return new double[] {
            a + half, b + side, a + side, b + half, a - side, b + half, a - half, b + side,
            a - half, b - side, a - side, b - half, a + side, b - half, a + half, b - side };
    }

    // A log or a body in a sack: an octagonal prism lying along x from x0 to x1, its axis at (y, z), half its width half.
    static LevelBuilder.Brush Lying(double x0, double x1, double y, double z, double half, string texture)
    {
        return LevelBuilder.Prism('x', RoundSection(y, z, half), x0, x1, LevelBuilder.All(texture));
    }

    // The same lying along y from y0 to y1, its axis at (x, z).
    static LevelBuilder.Brush LyingAlongY(double y0, double y1, double x, double z, double half, string texture)
    {
        return LevelBuilder.Prism('y', RoundSection(x, z, half), y0, y1, LevelBuilder.All(texture));
    }

    // A tool leaning against the west wall (x 0), in the plane y: the head of rusty iron stands on the floor (12 high)
    // with its lower end at x foot, the handle of boards goes on in the same line up to the wall, top above the floor. The
    // head is the blade of a shovel (10 wide across y) or, with fork, the three prongs of a pitchfork.
    // The line leans back by (foot - 2) units in x over top units up, so over the 12 of the head it comes
    // back by 12 (foot - 2) / top. Example: foot 18, top 60 above the floor: the head ends 3.2 nearer the wall.
    static void AddLeaningTool(List<LevelBuilder.Brush> brushes, double y, double foot, double floor, double top, bool fork)
    {
        LevelBuilder.TextureChooser iron = LevelBuilder.All(RustyIron);
        double neck = foot - 12 * (foot - 2) / top;
        brushes.Add(LevelBuilder.Beam('y', neck, floor + 12, 2, floor + top, 2, y - 1, y + 1, boards));
        if (fork)
            foreach (double dy in new double[] { -4, 0, 4 })
                brushes.Add(LevelBuilder.Beam('y', foot, floor, neck, floor + 12, 1, y + dy - 0.5, y + dy + 0.5, iron));
        else
            brushes.Add(LevelBuilder.Beam('y', foot, floor, neck, floor + 12, 1, y - 5, y + 5, iron));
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
        //   - the side aisles between the walls (x 0, 768) and the bases of the pillars: 184 units (5.75 m).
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

        // --- The balcony and the choir loft (their floor at z 128, see ChapelInterior.cs) -------------------------------

        // What is stored up here stands against the walls, in a strip 1.5 m deep (x 0..48 along the west wall, y 0..40
        // along the south wall), so a way of more than 3 m stays clear along the railing to walk round and fight (the
        // railing stands at x 152..160 and y 152..160). The ends of the two stairs stay clear: the north one comes up at
        // y 1120..1200, the south one at x 672..768.
        double balcony = 128;

        // Sacks of grain, two lying along the wall and one on them.
        brushes.Add(LyingAlongY(188, 244, 10, balcony + 9, 9, Sackcloth));
        brushes.Add(LyingAlongY(190, 242, 28, balcony + 9, 9, Sackcloth));
        brushes.Add(LyingAlongY(196, 240, 19, balcony + 25, 8, Sackcloth));

        // Crates, one on two.
        AddCrate(brushes, 4, 300, balcony);
        AddCrate(brushes, 4, 332, balcony);
        AddCrate(brushes, 4, 316, balcony + 32);

        // Two bodies in sacks laid out along the wall.
        brushes.Add(LyingAlongY(440, 496, 13, balcony + 8, 8, Sackcloth));
        brushes.Add(LyingAlongY(448, 504, 33, balcony + 8, 8, Sackcloth));

        // A workbench of boards (1 m high) with a shelf under it, a crate on it, and a shovel and a pitchfork leaning on
        // the wall beside it.
        brushes.Add(LevelBuilder.Box(2, 600, balcony + 28, 34, 680, balcony + 32, boards));
        brushes.Add(LevelBuilder.Box(4, 604, balcony + 8, 32, 676, balcony + 10, boards));
        foreach (double y in new double[] { 602, 674 })
            foreach (double x in new double[] { 4, 28 })
                brushes.Add(LevelBuilder.Box(x, y, balcony, x + 4, y + 4, balcony + 28, boards));
        AddCrate(brushes, 2, 640, balcony + 32);
        AddLeaningTool(brushes, 700, 18, balcony, 60, false);
        AddLeaningTool(brushes, 716, 20, balcony, 64, true);

        // Two coffins, one on the other.
        AddCoffin(brushes, 20, 780, balcony);
        AddCoffin(brushes, 20, 786, balcony + 17);

        // Planks leaning against the wall, the boards of broken pews.
        for (int plank = 0; plank < 4; plank++)
        {
            double y = 920 + plank * 18;
            brushes.Add(LevelBuilder.Beam('y', 26 - plank * 2, balcony, 3, balcony + 70 - plank * 6, 3, y, y + 14, boards));
        }

        // A sack and a crate before the north stair, a crate beyond it.
        brushes.Add(LyingAlongY(1020, 1056, 13, balcony + 8, 8, Sackcloth));
        AddCrate(brushes, 4, 1064, balcony);
        AddCrate(brushes, 4, 1240, balcony);

        // The loft: crates in the corner with the balcony, two bodies in sacks, the ruin of the organ in the middle of
        // the south wall, sacks of grain.
        AddCrate(brushes, 4, 4, balcony);
        AddCrate(brushes, 4, 4, balcony + 32);
        AddCrate(brushes, 36, 4, balcony);
        brushes.Add(Lying(200, 256, 13, balcony + 8, 8, Sackcloth));
        brushes.Add(Lying(206, 262, 31, balcony + 8, 8, Sackcloth));

        // The organ: a case of boards (1.5 m high) with a ledge for the keys, and pipes of rusty iron rising from it,
        // longest in the middle; two pipes are gone and one lies on the floor in front of the case.
        brushes.Add(LevelBuilder.Box(320, 0, balcony, 448, 24, balcony + 48, boards));
        brushes.Add(LevelBuilder.Box(344, 24, balcony + 28, 424, 34, balcony + 32, boards));
        for (int pipe = 0; pipe < 10; pipe++)
        {
            if (pipe == 3 || pipe == 7) continue;
            double x = 330 + pipe * 12, height = 112 - Math.Abs(pipe - 4.5) * 14;
            brushes.Add(LevelBuilder.Prism('z', RoundSection(x, 10, 4), balcony + 48, balcony + 48 + height,
                                           LevelBuilder.All(RustyIron)));
        }
        brushes.Add(Lying(456, 520, 36, balcony + 4, 4, RustyIron));

        brushes.Add(Lying(528, 584, 12, balcony + 9, 9, Sackcloth));
        brushes.Add(Lying(530, 582, 30, balcony + 9, 9, Sackcloth));
        brushes.Add(Lying(536, 578, 21, balcony + 25, 8, Sackcloth));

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

        // --- The courtyard, east of the path ----------------------------------------------------------------------------

        // The free part east of the cobblestones: x 608..928 (the parapet stands at 928..960), y -672 (the south parapet)
        // to -176 (the steps). Everything stands along its edges, the middle (x 640..832, y -540..-176) stays open for a
        // crowd of enemies; between any two props a way of at least 2.5 m (80 units), or none at all where a corner is
        // closed off.
        LevelBuilder.TextureChooser beams = LevelBuilder.All(DarkBeams);
        LevelBuilder.TextureChooser canvas = LevelBuilder.All(Canvas), sandstone = LevelBuilder.All(Sandstone);
        LevelBuilder.TextureChooser plinth = LevelBuilder.All(DarkPlinth);

        // The plague pyre in the south-east corner (x 800..900, y -640..-540): a crib of charred logs in three layers,
        // crossing (along x, along y, along x), two bodies on top, one burnt black; round it a patch of ash and embers,
        // 1 unit thick, flat enough to walk over.
        brushes.Add(LevelBuilder.Box(768, -672, Ground, 928, -512, Ground + 1, LevelBuilder.All(AshEmbers)));
        for (int log = 0; log < 4; log++)
        {
            double across = -632 + log * 28;
            brushes.Add(Lying(800, 900, across, Ground + 7, 7, Charred));
            brushes.Add(LyingAlongY(-640, -540, 808 + log * 28, Ground + 19, 7, Charred));
            brushes.Add(Lying(800, 900, across, Ground + 31, 7, Charred));
        }
        brushes.Add(Lying(814, 870, -604, Ground + 45, 7, Sackcloth));
        brushes.Add(Lying(824, 880, -576, Ground + 45, 7, Charred));

        // The shelter of the sick along the east parapet (x 828..936, y -484..-284): four posts of dark beams under a roof
        // of canvas sloping down to the parapet (from 96 above the ground at x 828 to 76 at x 936: the slope drops 20 over
        // 108 units, so at the east posts, x 914, its underside is 96 - 20 * 86 / 108 = 80 up). Under it four cots of
        // beams with a mattress of sackcloth, from the parapet out (x 852..916, 2 m), two with a body on them.
        foreach (double y in new double[] { -476, -298 })
        {
            brushes.Add(LevelBuilder.Box(834, y - 3, Ground, 840, y + 3, Ground + 94, beams));
            brushes.Add(LevelBuilder.Box(912, y - 3, Ground, 918, y + 3, Ground + 80, beams));
        }
        brushes.Add(LevelBuilder.Prism('y', new double[] {
            828, Ground + 96, 936, Ground + 76, 936, Ground + 79, 828, Ground + 99 }, -484, -284, canvas));
        for (int cot = 0; cot < 4; cot++)
        {
            double y = -468 + cot * 48;
            brushes.Add(LevelBuilder.Box(852, y, Ground, 916, y + 24, Ground + 10, beams));
            brushes.Add(LevelBuilder.Box(854, y + 2, Ground + 10, 914, y + 22, Ground + 13, LevelBuilder.All(Sackcloth)));
            if (cot == 0 || cot == 2) brushes.Add(Lying(858, 910, y + 12, Ground + 19, 6, Sackcloth));
        }

        // A broken cart by the south parapet, west of the pyre: its bed of dark beams (x 616..696, y -648..-608) lies
        // tilted, the south side on the ground where its wheel broke off, the north side on the other wheel (radius 18).
        // The bed and its north side board are prisms along x through their outlines in y and z: from the ground at
        // y -648 up to 18..22 at y -608. The broken wheel lies flat by the gate, the shafts rest on the ground east of it.
        brushes.Add(LevelBuilder.Prism('x', new double[] {
            -648, Ground, -648, Ground + 4, -608, Ground + 22, -608, Ground + 18 }, 616, 696, beams));
        brushes.Add(LevelBuilder.Box(616, -648, Ground, 696, -645, Ground + 14, beams));
        brushes.Add(LevelBuilder.Box(616, -611, Ground + 18, 696, -608, Ground + 34, beams));
        brushes.Add(LevelBuilder.Prism('y', RoundSection(656, Ground + 18, 18), -606, -602, beams));
        brushes.Add(LevelBuilder.Prism('z', RoundSection(560, -560, 18), Ground, Ground + 4, beams));
        foreach (double y in new double[] { -644, -616 })
            brushes.Add(LevelBuilder.Beam('y', 696, Ground + 10, 760, Ground + 2, 4, y, y + 4, beams));

        // A heap of rubble piled in the north-east corner, with blocks of the
        // sandstone of the chapel and of the dark plinth lying round it.
        brushes.Add(LevelBuilder.Pyramid(840, -280, 928, -184, Ground, Ground + 30, LevelBuilder.All(Rubble)));
        brushes.Add(LevelBuilder.Box(816, -304, Ground, 840, -288, Ground + 12, sandstone));
        brushes.Add(LevelBuilder.Box(820, -232, Ground, 836, -208, Ground + 16, plinth));
        brushes.Add(LevelBuilder.Box(868, -312, Ground, 896, -296, Ground + 10, sandstone));

        // A wayside cross at the south-east corner of the cobblestones, facing the path: two steps of dark plinth and a
        // cross of limestone 2.75 m high, its arms across y.
        brushes.Add(LevelBuilder.Box(624, -436, Ground, 664, -396, Ground + 8, plinth));
        brushes.Add(LevelBuilder.Box(632, -428, Ground + 8, 656, -404, Ground + 16, plinth));
        brushes.Add(LevelBuilder.Box(640, -420, Ground + 16, 648, -412, Ground + 88, limestone));
        brushes.Add(LevelBuilder.Box(640, -436, Ground + 64, 648, -396, Ground + 70, limestone));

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
