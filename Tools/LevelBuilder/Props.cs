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
    const string Granite = "Episode1/Stone_LichenGranite";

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

    // A barrel standing upright, its middle at (x, y), from z0: an octagonal prism of boards 24 across and 30 high,
    // with two hoops of rusty iron round it (a little wider, 3 high, 4 from the top and the bottom).
    static void AddBarrel(List<LevelBuilder.Brush> brushes, double x, double y, double z0)
    {
        brushes.Add(LevelBuilder.Prism('z', RoundSection(x, y, 12), z0, z0 + 30, boards));
        foreach (double z in new double[] { z0 + 4, z0 + 23 })
            brushes.Add(LevelBuilder.Prism('z', RoundSection(x, y, 12.6), z, z + 3, LevelBuilder.All(RustyIron)));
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

    // A lumpy round polygon for a frustum: its corners evenly spread round (x, y), the first at startAngle degrees from
    // east, corner i radii[i] away from the middle. With 5 corners or more and radii that differ by a third at most it
    // stays convex. Example: radii { 10, 12, 9, 11 } at 0 degrees: corners (10, 0), (0, 12), (-9, 0), (0, -11).
    static double[] Lumpy(double x, double y, double[] radii, double startAngle)
    {
        double[] polygon = new double[radii.Length * 2];
        for (int i = 0; i < radii.Length; i++)
        {
            double angle = (startAngle + i * 360.0 / radii.Length) * Math.PI / 180;
            polygon[i * 2] = x + radii[i] * Math.Cos(angle);
            polygon[i * 2 + 1] = y + radii[i] * Math.Sin(angle);
        }
        return polygon;
    }

    // A round stack of straw (2.25 m wide, 2 m high) standing at (x, y) on z0: tiers of 16 sides, each a frustum from one
    // radius to the next, so the outline bellies out a third of the way up and closes into a dome. The top leans a little
    // east, as stacks settle. A thin lumpy skirt of fallen straw hides where the stack meets the ground.
    static void AddHaystack(List<LevelBuilder.Brush> brushes, double x, double y, double z0)
    {
        double[] heights = { 0, 10, 26, 38, 48, 56, 62, 65 };
        double[] radii = { 31, 35, 36, 32, 25, 16, 7, 2 };
        double[] lean = { 0, 0, 0.5, 1, 1.5, 2, 2.5, 2.5 };
        LevelBuilder.TextureChooser straw = LevelBuilder.All(Straw);
        for (int tier = 0; tier + 1 < heights.Length; tier++)
        {
            double[] ring = new double[16];
            for (int i = 0; i < 16; i++) ring[i] = radii[tier];
            // The top of a tier is its bottom shrunk to the next radius and moved by the change of the lean.
            brushes.Add(LevelBuilder.Frustum(Lumpy(x + lean[tier], y, ring, 11.25), z0 + heights[tier], z0 + heights[tier + 1],
                                             radii[tier + 1] / radii[tier], lean[tier + 1] - lean[tier], 0, straw));
        }
        brushes.Add(LevelBuilder.Frustum(Lumpy(x, y, new double[] { 40, 43, 38, 42, 44, 39, 41, 37, 43, 40 }, 10),
                                         z0, z0 + 3, 0.85, 0, 0, straw));
    }

    // A heap of rubble 30 high and about 90 across, built round (0, 0) and then turned by quarter turns and moved to
    // (x, y) (see LevelBuilder.Turned), so two heaps of the same shape look different: a wide lumpy base, a smaller lump on
    // it and a cap, and three low lumps spilled round it.
    static void AddRubbleHeap(List<LevelBuilder.Brush> brushes, double x, double y, double z0, int quarterTurns)
    {
        LevelBuilder.TextureChooser rubble = LevelBuilder.All(Rubble);
        List<LevelBuilder.Brush> heap = new List<LevelBuilder.Brush> {
            LevelBuilder.Frustum(Lumpy(0, 0, new double[] { 44, 38, 46, 40, 43, 36, 45, 39 }, 0), z0, z0 + 14,
                                 0.6, 3, -2, rubble),
            LevelBuilder.Frustum(Lumpy(3, -2, new double[] { 25, 21, 26, 22, 24, 20, 23 }, 15), z0 + 13, z0 + 26, 0.35, -2, 1,
                                 rubble),
            LevelBuilder.Frustum(Lumpy(1, -1, new double[] { 9, 8, 10, 7, 9 }, 0), z0 + 25, z0 + 30, 0.3, 1, 0, rubble),
            LevelBuilder.Frustum(Lumpy(-34, 30, new double[] { 16, 13, 15, 12, 14, 11 }, 0), z0, z0 + 8, 0.4, 2, -2, rubble),
            LevelBuilder.Frustum(Lumpy(34, -38, new double[] { 14, 12, 15, 11, 13 }, 20), z0, z0 + 7, 0.35, 0, 0, rubble),
            LevelBuilder.Frustum(Lumpy(-24, -40, new double[] { 12, 10, 11, 9, 12 }, 10), z0, z0 + 6, 0.4, 0, 0, rubble) };
        foreach (LevelBuilder.Brush brush in heap)
            brushes.Add(LevelBuilder.Turned(brush, quarterTurns, x, y));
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

    // A fence of the graveyard's kind (see Graveyard.AddFence) on any line: along y (alongY) or along x, from from to to,
    // its middle line at at. A curb of limestone 16 wide and 8 high; on it bars of rusty iron every 16 with a spear
    // point each, held by two rails; posts of limestone every 4 m (and at both ends) with a pyramid on top. Its bars
    // reach 48 above the ground and their points 56: higher than a jump (45.6), so nobody climbs over it.
    // With a gate (gateFrom < gateTo): between those two the fence is a gate of two leaves, closed, chained and locked,
    // between two tall posts (2.75 m) with a cap and a knob, so it shows from far that the way goes on behind it.
    static void AddIronFence(List<LevelBuilder.Brush> brushes, bool alongY, double from, double to, double at,
                             double gateFrom, double gateTo)
    {
        LevelBuilder.TextureChooser iron = LevelBuilder.All(RustyIron), limestone = LevelBuilder.All(Limestone);
        // A box from a0 to a1 along the fence and c0 to c1 across it (c measured from its middle line), z0 to z1.
        Action<double, double, double, double, double, double, LevelBuilder.TextureChooser> box =
            (a0, a1, c0, c1, z0, z1, texture) => brushes.Add(alongY
                ? LevelBuilder.Box(at + c0, a0, z0, at + c1, a1, z1, texture)
                : LevelBuilder.Box(a0, at + c0, z0, a1, at + c1, z1, texture));
        // A pyramid over a0..a1 along and c0..c1 across, from z0 up to its point at z1.
        Action<double, double, double, double, double, double, LevelBuilder.TextureChooser> pyramid =
            (a0, a1, c0, c1, z0, z1, texture) => brushes.Add(alongY
                ? LevelBuilder.Pyramid(at + c0, a0, at + c1, a1, z0, z1, texture)
                : LevelBuilder.Pyramid(a0, at + c0, a1, at + c1, z0, z1, texture));
        bool hasGate = gateFrom < gateTo;
        double curbTop = Ground + 8, top = Ground + 48;
        box(from, to, -8, 8, Ground, curbTop, limestone);

        // The posts: at both ends and every 128 between them (none in the way of the gate), and the two posts of the
        // gate. Then the stretches of bars between them (none across the gate).
        List<double> posts = new List<double>();
        for (double a = from; a < to - 64; a += 128)
            if (!hasGate || a + 16 <= gateFrom - 16 || a >= gateTo + 16) posts.Add(a);
        posts.Add(to - 16);
        if (hasGate)
        {
            posts.RemoveAll(a => a == gateFrom - 16 || a == gateTo);
            posts.Add(gateFrom - 16);
            posts.Add(gateTo);
        }
        posts.Sort();
        foreach (double a in posts)
        {
            if (hasGate && (a == gateFrom - 16 || a == gateTo))
            {
                // A post of the gate: 88 high, a cap 2 wider all round, a knob on the cap.
                box(a - 2, a + 18, -12, 12, Ground, Ground + 88, limestone);
                box(a - 4, a + 20, -14, 14, Ground + 88, Ground + 94, limestone);
                pyramid(a, a + 16, -8, 8, Ground + 94, Ground + 108, limestone);
                continue;
            }
            box(a, a + 16, -8, 8, curbTop, top + 8, limestone);
            pyramid(a - 2, a + 18, -10, 10, top + 8, top + 20, limestone);
        }
        for (int p = 0; p + 1 < posts.Count; p++)
        {
            double a0 = posts[p] + 16, a1 = posts[p + 1];
            if (hasGate && a0 >= gateFrom && a1 <= gateTo) continue;
            foreach (double z in new double[] { curbTop + 8, top - 12 })
                box(a0, a1, -3, 3, z, z + 3, iron);
            for (double a = a0 + 8; a < a1 - 4; a += 16)
            {
                box(a - 2, a + 2, -2, 2, curbTop, top, iron);
                pyramid(a - 3, a + 3, -3, 3, top, top + 8, iron);
            }
        }

        // The gate, closed: two leaves meeting in the middle, each a frame of two rails and two stiles with bars every
        // 12 rising higher than the fence (64, points to 72); a chain wound round the two middle stiles at the height of
        // a hand, and a padlock hanging from it on the +c side (the side of the player where the fence is used).
        if (hasGate)
        {
            double middle = (gateFrom + gateTo) / 2, gateTop = Ground + 64;
            foreach (double[] leaf in new double[][] { new double[] { gateFrom, middle }, new double[] { middle, gateTo } })
            {
                foreach (double z in new double[] { curbTop + 4, gateTop - 14 })
                    box(leaf[0], leaf[1], -3, 3, z, z + 4, iron);
                box(leaf[0], leaf[0] + 4, -3, 3, curbTop, gateTop, iron);
                box(leaf[1] - 4, leaf[1], -3, 3, curbTop, gateTop, iron);
                for (double a = leaf[0] + 10; a < leaf[1] - 6; a += 12)
                {
                    box(a - 2, a + 2, -2, 2, curbTop, gateTop, iron);
                    pyramid(a - 3, a + 3, -3, 3, gateTop, gateTop + 8, iron);
                }
            }
            box(middle - 7, middle + 7, -5, 5, Ground + 38, Ground + 41, iron);
            box(middle - 7, middle + 7, -5, 5, Ground + 44, Ground + 47, iron);
            box(middle - 3, middle + 3, 5, 9, Ground + 28, Ground + 38, iron);
        }
    }

    // The bodies in sacks and the heaps of sacks of grain: models (Tools/Blender/MakeBodySack.py, MakeStreetProps.py),
    // written as misc_model by Entities. Each: x, y, the floor under it, and the way it lies (degrees, as the angle of the
    // map: 0 along x, 90 along y; 180 and 270 the head the other way). The angle of a misc_model is the way the front of
    // its model faces (see World::CalculateMapModelRotation), and these models lie across their front, along their own x:
    // a quarter is taken off when they are written.
    static readonly List<double[]> Bodies = new List<double[]>();
    static readonly List<double[]> SackHeaps = new List<double[]>();
    const double BodyHalfHeight = 4.3;
    const double SacksHalfHeight = 14.2;

    static void AddBody(double x, double y, double floor, double angle) { Bodies.Add(new double[] { x, y, floor, angle }); }
    static void AddSacks(double x, double y, double floor, double angle) { SackHeaps.Add(new double[] { x, y, floor, angle }); }

    public static List<LevelBuilder.Brush> Build()
    {
        Bodies.Clear();
        SackHeaps.Clear();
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

        // Two coffins before the steps of the altar, on the east side.
        AddCoffin(brushes, 600, 1124, Floor);
        AddCoffin(brushes, 648, 1132, Floor);

        // Under the balcony, against the west wall: barrels, crates (two of them stacked), sacks, a pile of logs,
        // coffins one on the other, a broken pew lying on its back, two bodies in sacks. Everything stays within x 0..112,
        // so more than 2 m stay clear to the bases of the pillars (x 184).
        AddBarrel(brushes, 16, 208, Floor);
        AddBarrel(brushes, 16, 236, Floor);
        AddBarrel(brushes, 40, 222, Floor);
        AddBarrel(brushes, 28, 222, Floor + 30);
        AddSacks(22, 326, Floor, 90);
        AddCrate(brushes, 32, 448, Floor);
        AddCrate(brushes, 32, 480, Floor);
        AddCrate(brushes, 32, 464, Floor + 32);
        // The logs: three lying along the wall, two on them, one on top (each 12 across, in the hollows of the row under).
        for (int layer = 0; layer < 3; layer++)
            for (int log = 0; log < 3 - layer; log++)
                brushes.Add(LyingAlongY(576, 640, 8 + 12 * log + 6 * layer, Floor + 6 + 10.4 * layer, 6, DarkBeams));
        AddCrate(brushes, 64, 736, Floor);
        AddCoffin(brushes, 20, 800, Floor);
        AddCoffin(brushes, 20, 806, Floor + 17);
        AddPew(brushes, 40, 112, 960, Floor, true, true);
        AddBody(13, 1040, Floor, 90);
        AddBody(33, 1048, Floor, 270);

        // Under the choir loft, against the south wall (y 0..40), clear of the door of the tower (x 16..80), of the
        // leaves of the main door (x 312..456) and of the foot of the south stair (x 672..768): west of the door a table
        // with a crate on it and a barrel beside it; east of it crates and sacks of grain.
        brushes.Add(LevelBuilder.Box(168, 4, Floor + 26, 248, 36, Floor + 30, boards));
        foreach (double x in new double[] { 170, 242 })
            foreach (double y in new double[] { 6, 30 })
                brushes.Add(LevelBuilder.Box(x, y, Floor, x + 4, y + 4, Floor + 26, boards));
        AddCrate(brushes, 200, 4, Floor + 30);
        AddBarrel(brushes, 270, 18, Floor);
        AddCrate(brushes, 488, 4, Floor);
        AddCrate(brushes, 520, 4, Floor);
        AddCrate(brushes, 504, 4, Floor + 32);
        AddSacks(588, 21, Floor, 0);

        // --- The balcony and the choir loft (their floor at z 128, see ChapelInterior.cs) -------------------------------

        // What is stored up here stands against the walls, in a strip 1.5 m deep (x 0..48 along the west wall, y 0..40
        // along the south wall), so a way of more than 3 m stays clear along the railing to walk round and fight (the
        // railing stands at x 152..160 and y 152..160). The end of the stair stays clear: it comes up at x 672..768.
        double balcony = 128;

        // Sacks of grain, two lying along the wall and one on them.
        AddSacks(19, 216, balcony, 90);

        // Crates, one on two.
        AddCrate(brushes, 4, 300, balcony);
        AddCrate(brushes, 4, 332, balcony);
        AddCrate(brushes, 4, 316, balcony + 32);

        // Two bodies in sacks laid out along the wall.
        AddBody(13, 468, balcony, 90);
        AddBody(33, 476, balcony, 90);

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

        // A sack and a crate near the north end of the balcony, a crate in its corner.
        AddSacks(19, 1038, balcony, 90);
        AddCrate(brushes, 4, 1064, balcony);
        AddCrate(brushes, 4, 1240, balcony);

        // The loft: crates in the corner with the balcony, two bodies in sacks, the ruin of the organ in the middle of
        // the south wall, sacks of grain.
        AddCrate(brushes, 4, 4, balcony);
        AddCrate(brushes, 4, 4, balcony + 32);
        AddCrate(brushes, 36, 4, balcony);
        AddBody(228, 13, balcony, 0);
        AddBody(234, 31, balcony, 180);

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

        AddSacks(556, 21, balcony, 0);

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

        // Bodies in sacks lying south of the bell tower: two side by side (a body is 17 units wide), one more lying in
        // the groove between them, its bottom sunk 4 units below their tops.
        AddBody(-28, -271, Ground, 0);
        AddBody(-28, -254, Ground, 180);
        AddBody(-24, -262.5, Ground + 4.5, 0);

        // A stack of straw in the south-west corner, and a broken fence of boards along the west parapet: posts every 2 m,
        // two rails, one post leaning, rails missing in two gaps.
        AddHaystack(brushes, -240, -624, Ground);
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

        // The free part in the south-east: x 608..928 (the parapet stands at 928..960), y -672 (the south parapet)
        // to -176 (the steps). Everything stands along its edges, the middle (x 640..832, y -540..-176) stays open for a
        // crowd of enemies; between any two props a way of at least 2.5 m (80 units), or none at all where a corner is
        // closed off.
        LevelBuilder.TextureChooser beams = LevelBuilder.All(DarkBeams);
        LevelBuilder.TextureChooser canvas = LevelBuilder.All(Canvas), sandstone = LevelBuilder.All(Sandstone);
        LevelBuilder.TextureChooser plinth = LevelBuilder.All(DarkPlinth);

        // The plague pyre in the south-east corner (x 800..900, y -640..-540): a crib of charred logs in three layers,
        // crossing (along x, along y, along x), two burnt bodies on top, black as the logs; round it a patch of ash and embers,
        // 1 unit thick, flat enough to walk over.
        brushes.Add(LevelBuilder.Box(768, -672, Ground, 928, -512, Ground + 1, LevelBuilder.All(AshEmbers)));
        for (int log = 0; log < 4; log++)
        {
            double across = -632 + log * 28;
            brushes.Add(Lying(800, 900, across, Ground + 7, 7, Charred));
            brushes.Add(LyingAlongY(-640, -540, 808 + log * 28, Ground + 19, 7, Charred));
            brushes.Add(Lying(800, 900, across, Ground + 31, 7, Charred));
        }
        brushes.Add(Lying(814, 870, -604, Ground + 45, 7, Charred));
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
            if (cot == 0 || cot == 2) AddBody(884, y + 12, Ground + 13, 0);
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
        AddRubbleHeap(brushes, 884, -232, Ground, 0);
        brushes.Add(LevelBuilder.Box(804, -268, Ground, 828, -252, Ground + 12, sandstone));
        brushes.Add(LevelBuilder.Box(820, -232, Ground, 836, -208, Ground + 16, plinth));
        brushes.Add(LevelBuilder.Box(880, -296, Ground, 908, -282, Ground + 10, sandstone));

        // A wayside cross south-east of the steps, 4 m from the path, facing the path: two steps of dark plinth and a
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
        brushes.Add(LevelBuilder.Box(1226, 1557, Ground + 4, 1238, 1565, Ground + 22, iron));
        AddCoffin(brushes, 1320, 1488, Ground);

        // --- Behind the fence west of the chapel ----------------------------------------------------------------------

        // The strip between the west parapet (its inner face at x -288) and the buttresses of the nave (x -96..-32 at
        // y 256, 512, 768, 1024), seen through the fence from the courtyard: what a gravedigger keeps out of sight.
        LevelBuilder.TextureChooser granite = LevelBuilder.All(Granite), shingles = LevelBuilder.All(Shingles);

        // A lean-to shed against the parapet (x -288..-204, y 128..256): a back wall of boards above the parapet, two
        // posts in front, side walls, and a roof of shingles sloping down to the front (72 above the ground at the
        // back, 56 at the front); logs stacked inside along y.
        // (The back wall is 12 thick, so its front is not in the plane of the posts of the parapet.)
        brushes.Add(LevelBuilder.Box(-288, 128, Ground, -276, 256, Ground + 72, boards));
        foreach (double y in new double[] { 128, 252 })
            brushes.Add(LevelBuilder.Box(-284, y, Ground, -212, y + 4, Ground + 56, boards));
        foreach (double y in new double[] { 132, 246 })
            brushes.Add(LevelBuilder.Box(-216, y, Ground, -210, y + 6, Ground + 58, beams));
        brushes.Add(LevelBuilder.Prism('y', new double[] {
            -292, Ground + 72, -200, Ground + 56, -200, Ground + 60, -292, Ground + 76 }, 120, 264, shingles));
        for (int layer = 0; layer < 3; layer++)
            for (int log = 0; log < 4 - layer; log++)
                brushes.Add(LyingAlongY(140, 240, -276 + log * 16 + layer * 8, Ground + 8 + layer * 14, 8, Boards));

        // Old headstones taken off their graves, leaning against the plinth of the nave (x -48) between two
        // buttresses: slabs of granite slanting from the ground at x -84 up to the plinth.
        for (int slab = 0; slab < 4; slab++)
        {
            double y = 368 + slab * 30, height = 36 + (slab % 2) * 8;
            brushes.Add(LevelBuilder.Beam('y', -84 + slab * 2, Ground, -54, Ground + height, 6, y, y + 22, granite));
        }

        // A broken statue: its plinth of dark stone, the figure of sandstone fallen off it, its head beside it.
        brushes.Add(LevelBuilder.Box(-224, 608, Ground, -176, 656, Ground + 24, plinth));
        brushes.Add(Lying(-280, -228, 690, Ground + 10, 10, Sandstone));
        brushes.Add(LevelBuilder.Prism('z', RoundSection(-268, 728, 6), Ground, Ground + 12, sandstone));

        // A heap of rubble and blocks of sandstone where the masons left them.
        AddRubbleHeap(brushes, -240, 944, Ground, 2);
        brushes.Add(LevelBuilder.Box(-184, 912, Ground, -152, 936, Ground + 16, sandstone));
        brushes.Add(LevelBuilder.Box(-188, 952, Ground, -164, 968, Ground + 12, sandstone));
        brushes.Add(LevelBuilder.Box(-184, 940, Ground + 16, -160, 956, Ground + 28, sandstone));

        // Crates and sacks by the parapet further north.
        AddCrate(brushes, -278, 1120, Ground);
        AddCrate(brushes, -278, 1152, Ground);
        AddCrate(brushes, -278, 1136, Ground + 32);
        AddSacks(-270, 1223, Ground, 90);

        // --- Fences closing off the back of the chapel ----------------------------------------------------------------

        // The player reaches the chapel and the graveyard with the mausoleum, not the narrow strip west of the chapel
        // and the ground behind the apse (trees and bushes go there later, as models). Two fences close them off:
        //   - across the west path, north of the woodpile: from the west parapet (its inner face at x -288) to the plinth
        //     of the bell tower (x -112), at y -150;
        //   - between the graveyard and the ground behind the apse: from the north-east corner of the nave (x 824, the
        //     plinth ends at 816) north to y 1600 (north of the last row of graves), east to x 1008, and north to the
        //     north parapet (its inner face at y 1856). x 1008 runs between two graves of the row along the north parapet
        //     (x 928..992 and 1024..1088). Where the gravel loop round the apse (y 1600..1696) meets the alley, the
        //     fence has a closed and locked gate (y 1608..1696), so the loop and the old graves behind it are seen but not
        //     reached.
        AddIronFence(brushes, false, -288, -112, -150, 0, 0);
        AddIronFence(brushes, true, 1312, 1608, 824, 0, 0);
        AddIronFence(brushes, false, 816, 1016, 1600, 0, 0);
        AddIronFence(brushes, true, 1592, 1856, 1008, 1608, 1696);

        // The clip round the trunks of the trees (see Trees).
        foreach (double[] tree in Trees)
        {
            int kind = (int)tree[0];
            double half = TrunkHalfWidths[kind];
            if (half > 0)
                brushes.Add(LevelBuilder.Box(tree[1] - half, tree[2] - half, Ground, tree[1] + half, tree[2] + half,
                                             Ground + TrunkHeights[kind], LevelBuilder.All(Clip)));
        }

        // The chains of the lanterns under the balcony and the loft (see HangingLanterns): two links of iron from the
        // underside of the planks down to the ring of the lantern, the second turned crosswise to the first.
        foreach (double[] lantern in HangingLanterns)
        {
            double x = lantern[0], y = lantern[1], ring = BalconyUnderside - ChainLength;
            brushes.Add(LevelBuilder.Box(x - 0.6, y - 1.5, ring, x + 0.6, y + 1.5, ring + ChainLength / 2 + 0.4, iron));
            brushes.Add(LevelBuilder.Box(x - 1.5, y - 0.6, ring + ChainLength / 2 - 0.4, x + 1.5, y + 0.6,
                                         BalconyUnderside, iron));
        }
        return brushes;
    }

    // The lanterns that light the inside of the chapel (it is dark under the balcony and the loft without them):
    //   - hanging on short chains under the planks of the balcony (along its middle, x 80, between its posts) and of
    //     the loft (along its middle, y 80, one over the main door), their bottoms 2.9 m up, over the heads and the
    //     crates (64 at most) stacked under them;
    //   - standing on the posts of the railings (8 x 8, their tops at 156): three along the balcony, two along the loft
    //     on both sides of the organ.
    // { x, y } each. A lantern is 11.8 high (half 5.9, see Abomination.fgd), its ring at its top.
    const double BalconyUnderside = 112, ChainLength = 8, RailingPostTop = 156, LanternHalfHeight = 5.9;
    static readonly double[][] HangingLanterns = {
        new double[] { 80, 288 }, new double[] { 80, 544 }, new double[] { 80, 800 }, new double[] { 80, 1056 },
        new double[] { 224, 80 }, new double[] { 384, 80 }, new double[] { 560, 80 }, new double[] { 712, 80 } };
    static readonly double[][] RailingLanterns = {
        new double[] { 156, 292 }, new double[] { 156, 804 }, new double[] { 156, 1116 },
        new double[] { 284, 156 }, new double[] { 540, 156 } };

    // The light sources that belong to the props (see the boxes of their models in Abomination.fgd: an origin is the
    // middle of the model, so a model standing on something has its origin half its height above it):
    //   - the balcony (its floor at z 128): a lantern on the workbench (its top at 160), beside the crate on it, and
    //     candles on the floor at the foot of the coffins; the loft: two groups of candles on the ledge of the keys of
    //     the organ (y 24..34, its top at 160);
    //   - the courtyard: a lantern on the deck of the gallows (Ground + 48) in the corner by its steps; a lantern on the
    //     ground under the canvas of the shelter, between the second and the third cot (y -396..-372); and the glow of
    //     the embers of the plague pyre: a light with no model, low over the middle of the crib (x 800..900,
    //     y -640..-540), dull red, short, and smoke rising from the ash under the crib through the logs (a smoke entity:
    //     puffs with no flame).
    // The dead trees and the bushes (models of Tools/Blender/MakeTrees.py and MakeBushes.py, placed as misc_model):
    // { kind, x, y, angle }. kind: 0 DeadTree (the big gnarled one), 1 DeadTreeSlender, 2 DeadTreeBroken, 3 DeadBush,
    // 4 DeadBushLow, 5 BushRound and 6 BushTall (overgrown, in leaf: half of the bushes, so dry and green grow side by
    // side). The
    // places were checked against the brushes of the map (graves, props, the parapet, the paths): every trunk keeps
    // clear of them by its roots. The same models turned by different angles do not look the same. In the courtyard in
    // its free corners and along the south parapet; south of the fence of the graveyard (none before its gate);
    // behind the apse between the path and the row of graves along the north parapet, and among those graves; along
    // the strip west of the chapel.
    static readonly double[][] Trees = {
        new double[] { 0, -230, -290, 30 }, new double[] { 1, 150, -620, 200 }, new double[] { 2, 90, -330, 110 },
        new double[] { 1, 190, -420, 300 }, new double[] { 0, 720, -520, 75 },
        new double[] { 1, 1320, -100, 140 }, new double[] { 2, 1230, -95, 10 }, new double[] { 0, 160, 1730, 330 },
        new double[] { 1, 560, 1735, 60 }, new double[] { 2, 900, 1740, 190 }, new double[] { 0, -200, 1720, 120 },
        new double[] { 0, -200, 430, 215 }, new double[] { 1, -190, 800, 20 }, new double[] { 2, -170, 1250, 280 },
        new double[] { 1, -160, 1480, 160 },
        new double[] { 4, -150, -642, 0 }, new double[] { 5, 110, -640, 70 }, new double[] { 6, 540, -640, 150 },
        new double[] { 3, -150, -200, 230 }, new double[] { 5, 220, -110, 40 }, new double[] { 3, 560, -110, 310 },
        new double[] { 6, 780, -120, 100 }, new double[] { 4, 850, 200, 200 }, new double[] { 5, 850, 1200, 20 },
        new double[] { 4, 1100, 1740, 260 }, new double[] { 6, 1150, 1820, 120 }, new double[] { 4, 1160, 1600, 340 },
        new double[] { 3, -150, 1000, 80 }, new double[] { 5, -250, 1060, 180 }, new double[] { 4, 320, 1800, 290 },
        new double[] { 6, 704, 1800, 10 }, new double[] { 4, 32, 1800, 140 }, new double[] { 5, -250, 520, 250 },
        new double[] { 6, 416, 1800, 60 } };

    // Per kind: the model, half its height (its origin is the middle of its box, see MakeTrees.py: it stands 2 units
    // sunk into the ground), and the half width and height of the clip box round its trunk (models do not collide, so
    // an invisible box of clip stops the player and the dogs at the trunk; bushes are walked through).
    // The trees of the town use them too (see Forest.cs).
    public static readonly string[] TreeModels = { "DeadTree", "DeadTreeSlender", "DeadTreeBroken", "DeadBush",
                                                   "DeadBushLow", "BushRound", "BushTall" };
    public static readonly double[] TreeHalfHeights = { 105.4, 102.4, 48.0, 21.8, 12.8, 24.4, 30.2 };
    public static readonly double[] TrunkHalfWidths = { 11, 8, 12, 0, 0, 0, 0 };
    public static readonly double[] TrunkHeights = { 160, 160, 96, 0, 0, 0, 0 };
    // How far the wind sways the top of each kind (meters, the "windsway" of misc_model): the trees stand still, the
    // bushes sway a little, the leafy ones more (their clumps of leaves catch the wind).
    public static readonly double[] WindSways = { 0, 0, 0, 0.03, 0.03, 0.05, 0.05 };

    public static List<Dictionary<string, string>> Entities()
    {
        const double balcony = 128;
        List<Dictionary<string, string>> entities = new List<Dictionary<string, string>> {
            LevelBuilder.Entity("lantern", 18, 616, balcony + 32 + 5.9),
            LevelBuilder.Entity("candles", 40, 770, balcony + 4.1),
            LevelBuilder.Entity("candles", 360, 29, balcony + 32 + 4.1),
            LevelBuilder.Entity("candles", 408, 29, balcony + 32 + 4.1),
            LevelBuilder.Entity("lantern", 16, -552, Ground + 48 + 5.9),
            LevelBuilder.Entity("lantern", 846, -384, Ground + 5.9),
            LevelBuilder.Entity("point_light", 850, -590, Ground + 24, "intensity", "6", "range", "224",
                                "_color", "255 80 30"),
            LevelBuilder.Entity("smoke", 850, -590, Ground + 1, "rate", "1.5", "size", "2.1", "height", "3.5"),
        };
        foreach (double[] lantern in HangingLanterns)
            entities.Add(LevelBuilder.Entity("lantern", lantern[0], lantern[1],
                                             BalconyUnderside - ChainLength - LanternHalfHeight));
        foreach (double[] lantern in RailingLanterns)
            entities.Add(LevelBuilder.Entity("lantern", lantern[0], lantern[1], RailingPostTop + LanternHalfHeight));
        System.Globalization.CultureInfo culture = System.Globalization.CultureInfo.InvariantCulture;
        foreach (double[] body in Bodies)
            entities.Add(LevelBuilder.Entity("misc_model", body[0], body[1], body[2] + BodyHalfHeight, "model",
                                             "Models/Props/BodySack.glb", "angle", (body[3] - 90).ToString(culture)));
        foreach (double[] sacks in SackHeaps)
            entities.Add(LevelBuilder.Entity("misc_model", sacks[0], sacks[1], sacks[2] + SacksHalfHeight, "model",
                                             "Models/Props/Sacks.glb", "angle", (sacks[3] - 90).ToString(culture)));
        foreach (double[] tree in Trees)
        {
            int kind = (int)tree[0];
            System.Globalization.CultureInfo c = System.Globalization.CultureInfo.InvariantCulture;
            entities.Add(LevelBuilder.Entity("misc_model", tree[1], tree[2], Ground + TreeHalfHeights[kind] - 2,
                                             "model", "Models/Props/" + TreeModels[kind] + ".glb", "angle",
                                             tree[3].ToString(c), "windsway", WindSways[kind].ToString(c)));
        }
        return entities;
    }

    public static void Run(string mapPath)
    {
        List<LevelBuilder.Brush> brushes = Build();
        LevelBuilder.WriteLayer(mapPath, "Props", brushes, null, Entities(), null);
        Console.WriteLine("Props: " + brushes.Count + " brushes and " + Entities().Count + " entities written");
    }
}
