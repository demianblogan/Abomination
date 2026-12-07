using System;
using System.Collections.Generic;

// The graveyard of Chapel.map (see ChapelExpansion.html and DESIGN.md): east of the chapel and behind its apse, inside the
// parapet of the island. A low iron fence with an open gate closes it off from the courtyard; from the gate an alley
// runs north between two blocks of graves, the path from the side door of the chapel joins it, and behind the apse a
// strip stays free along one more row of graves, so the player can go round the chapel: courtyard, west path, behind the
// apse, graveyard, gate. In the north-east corner a mausoleum, its grate closed (a way into the crypt later).
//
// A grave is a mound of earth or a ledger of granite, with a headstone or a cross at its west end (the dead lie facing
// east). Which of them a grave has, and which headstone leans or is broken, is picked by a fixed rule from its place, so
// every run of the builder makes the same graveyard.
public static class Graveyard
{
    const string Earth = "Episode1/Floor_GraveEarth";
    const string Granite = "Episode1/Stone_LichenGranite";
    const string Limestone = "Episode1/Stone_Limestone";
    const string RustyIron = "Episode1/Metal_RustyIron";
    const string Boards = "Episode1/Wood_WeatheredBoards";
    const string Headstone = "Episode1/Grave_Headstone";
    const string Marble = "Episode1/Wall_DirtyMarble";

    const double Ground = -48;

    // The fence along y FenceY, from the east wall of the chapel (its plinth, x FenceWest) to the east parapet, its bars
    // FenceHeight high; the gate in it (x GateLeft..GateRight) is the south end of the alley.
    const double FenceY = -16, FenceWest = 816, FenceEast = 1408, FenceHeight = 48;
    const double GateLeft = 1056, GateRight = 1152;

    // The graves: rows every RowStep along y from FirstRow to LastRow; the x of their headstones in the block west of the
    // alley and in the block east of it. A grave is GraveLength along x (headstone and slab), GraveWidth along y.
    const double FirstRow = 96, LastRow = 1536, RowStep = 96, GraveLength = 64, GraveWidth = 32;
    static readonly double[] WestColumns = { 880, 968 };
    static readonly double[] EastColumns = { 1200, 1304 };

    // Where the west block stays free: the stair house of the crypt (y 480..800, see ChapelShell.AddCryptStair) and the
    // path from the side door to the alley.
    static readonly double[][] WestGaps = { new double[] { 480, 832 }, new double[] { 864, 992 } };

    // The row behind the apse, along the north parapet: its south edge (the feet of its graves) and the x of the west
    // sides of its graves.
    const double NorthRowY = 1776, NorthRowWest = -224, NorthRowEast = 1056;

    // The mausoleum: x MausoleumLeft..MausoleumRight, y MausoleumSouth..MausoleumNorth, its door in the middle of the
    // south side.
    const double MausoleumLeft = 1184, MausoleumRight = 1376, MausoleumSouth = 1632, MausoleumNorth = 1824;
    const double Floor = Ground + 16, WallTop = 160, Wall = 32, DoorLeft = 1248, DoorRight = 1312, DoorTop = 64;

    // The outline of a headstone with a rounded top, seen from its face (y across, z up), for a prism along x: width wide,
    // height high from the ground (the half circle of its top included), its middle at y middle, sheared north by lean
    // units per unit up (0 stands upright). With top lower than the full height it is broken off: the outline ends in a
    // slanted edge from top at its south side to top + 8 at its north side.
    static double[] HeadstoneOutline(double middle, double width, double height, double lean, double top)
    {
        double half = width / 2, shoulder = height - half;
        List<double> points = new List<double>();
        Action<double, double> add = (y, z) => { points.Add(y + (z - Ground) * lean); points.Add(z); };
        add(middle - half, Ground);
        add(middle + half, Ground);
        if (top < Ground + height)
        {
            add(middle + half, Math.Min(top + 8, Ground + shoulder));
            add(middle - half, Math.Min(top, Ground + shoulder));
        }
        else
        {
            // The half circle of the top, from the north shoulder over to the south one, in steps of 30 degrees.
            for (int step = 0; step <= 6; step++)
            {
                double angle = Math.PI * step / 6;
                add(middle + half * Math.Cos(angle), Ground + shoulder + half * Math.Sin(angle));
            }
        }
        return points.ToArray();
    }

    // Puts the picture of the face of a headstone (64 x 64 pixels) on the east face of a headstone: scaled so its width
    // covers y y0..y0+width and its height z from the top down to the ground, shifted so its corner is at (y0, top). The
    // east face has U along y and V down (see LevelBuilder.TextureAxes): u = y / ScaleU + OffsetU, v = -z / ScaleV +
    // OffsetV.
    static LevelBuilder.Brush WithPicture(LevelBuilder.Brush headstone, double y0, double width, double top)
    {
        foreach (LevelBuilder.Face face in headstone.Faces)
            if (face.Normal.X > 0.9)
            {
                face.Texture = Headstone;
                face.ScaleU = width / 64;
                face.ScaleV = (top - Ground) / 64;
                face.OffsetU = -y0 / face.ScaleU;
                face.OffsetV = top / face.ScaleV;
            }
        return headstone;
    }

    // One grave, built with its head at x headX, from y y0, its foot east (AddGrave turns it). kind (0..9) picks how it
    // looks:
    //   - what lies on it: a mound of earth with sloping sides, or (kinds 5, 8, 9) a ledger, a slab of granite;
    //   - what stands at its head: a headstone of granite with a rounded top and the picture of its face (kinds 5-7, 9),
    //     leaning north (2) or broken off (4); a cross of limestone on a little base (0, 8); a cross of rusty iron with
    //     its arms ending in knobs (1); a cross of weathered boards under a little gabled roof (3).
    static void AddGraveFacingEast(List<LevelBuilder.Brush> brushes, double headX, double y0, int kind)
    {
        double middle = y0 + GraveWidth / 2, footX = headX + GraveLength;
        LevelBuilder.TextureChooser granite = LevelBuilder.All(Granite), limestone = LevelBuilder.All(Limestone);
        LevelBuilder.TextureChooser iron = LevelBuilder.All(RustyIron), boards = LevelBuilder.All(Boards);

        if (kind == 5 || kind == 8 || kind == 9)
            brushes.Add(LevelBuilder.Box(headX + 8, y0 + 2, Ground, footX, y0 + GraveWidth - 2, Ground + 6, granite));
        else
            brushes.Add(LevelBuilder.Prism('x', new double[] {
                y0, Ground, y0 + GraveWidth, Ground, y0 + GraveWidth - 8, Ground + 12, y0 + 8, Ground + 12 },
                headX + 8, footX - 4, LevelBuilder.All(Earth)));

        switch (kind)
        {
            case 0:
            case 8:
                brushes.Add(LevelBuilder.Box(headX, middle - 8, Ground, headX + 12, middle + 8, Ground + 8, limestone));
                brushes.Add(LevelBuilder.Box(headX + 3, middle - 3, Ground + 8, headX + 9, middle + 3, Ground + 64, limestone));
                brushes.Add(LevelBuilder.Box(headX + 3, middle - 16, Ground + 40, headX + 9, middle + 16, Ground + 46,
                                             limestone));
                break;
            case 1:
                brushes.Add(LevelBuilder.Box(headX + 4, middle - 2, Ground, headX + 8, middle + 2, Ground + 60, iron));
                brushes.Add(LevelBuilder.Box(headX + 4, middle - 14, Ground + 42, headX + 8, middle + 14, Ground + 46, iron));
                foreach (double[] knob in new double[][] {
                             new double[] { middle - 16, Ground + 44 }, new double[] { middle + 16, Ground + 44 },
                             new double[] { middle, Ground + 62 } })
                    brushes.Add(LevelBuilder.Box(headX + 3, knob[0] - 3, knob[1] - 3, headX + 9, knob[0] + 3, knob[1] + 3,
                                                 iron));
                break;
            case 3:
                brushes.Add(LevelBuilder.Box(headX + 2, middle - 3, Ground, headX + 10, middle + 3, Ground + 68, boards));
                brushes.Add(LevelBuilder.Box(headX + 2, middle - 18, Ground + 40, headX + 10, middle + 18, Ground + 46,
                                             boards));
                brushes.Add(LevelBuilder.Prism('x', new double[] {
                    middle - 14, Ground + 66, middle + 14, Ground + 66, middle, Ground + 78 }, headX - 2, headX + 14, boards));
                break;
            case 2:
                brushes.Add(WithPicture(LevelBuilder.Prism('x', HeadstoneOutline(middle, 24, 40, 0.2, Ground + 40),
                                                           headX, headX + 8, granite), middle - 12, 24, Ground + 40));
                break;
            case 4:
                brushes.Add(WithPicture(LevelBuilder.Prism('x', HeadstoneOutline(middle, 24, 40, 0, Ground + 18),
                                                           headX, headX + 8, granite), middle - 12, 24, Ground + 40));
                break;
            default:
                double height = kind == 9 ? 48 : 40, width = kind == 9 ? 28 : 24;
                brushes.Add(WithPicture(LevelBuilder.Prism('x', HeadstoneOutline(middle, width, height, 0, Ground + height),
                                                           headX, headX + 8, granite), middle - width / 2, width,
                                        Ground + height));
                break;
        }
    }

    // One grave with the middle of its head at (headX, headY), its foot (and the face of its headstone, with the
    // picture) towards facing: 0 east (+x), 1 north (+y), 2 west, 3 south; so every grave faces the path beside it.
    // It is built facing east with its head at the origin (AddGraveFacingEast), then turned by quarter turns about z
    // and moved there (LevelBuilder.Turned).
    // The picture on the headstone is fitted again where it ended up. Its middle across is headY (on a face along y)
    // or headX (on a face along x), its width is 64 pixels times ScaleU. TextureAxes gives U = +y on both faces along x
    // and U = +x on both faces along y; seen from the front, the picture's right is +y on the east face and +x on the
    // south face, but -y on the west face and -x on the north face, so there ScaleU is negative (the picture is not
    // mirrored). With u = p / ScaleU + OffsetU along U, u = 0 must be at the left edge of the picture seen from the front:
    // OffsetU = -left / ScaleU. Example: facing west at headY 1000, width 24 (ScaleU -0.375): left is y 1012,
    // OffsetU = 1012 / 0.375, and u = (1012 - y) / 0.375 runs from 0 at y 1012 to 64 at y 988.
    static void AddGrave(List<LevelBuilder.Brush> brushes, double headX, double headY, int facing, int kind)
    {
        List<LevelBuilder.Brush> grave = new List<LevelBuilder.Brush>();
        AddGraveFacingEast(grave, 0, -GraveWidth / 2, kind);
        foreach (LevelBuilder.Brush brush in grave)
        {
            foreach (LevelBuilder.Face face in LevelBuilder.Turned(brush, facing, headX, headY).Faces)
            {
                if (face.Texture != Headstone) continue;
                double scale = Math.Abs(face.ScaleU), half = scale * 32;
                bool alongY = Math.Abs(face.Normal.X) > 0.9, flipped = face.Normal.X < -0.9 || face.Normal.Y > 0.9;
                double middle = alongY ? headY : headX;
                face.ScaleU = flipped ? -scale : scale;
                face.OffsetU = -(flipped ? middle + half : middle - half) / face.ScaleU;
            }
            brushes.Add(brush);
        }
    }

    // The kind of a grave from its place: the same place always gives the same kind, neighbours mostly differ.
    static int KindAt(int column, int row)
    {
        return (column * 7 + row * 13 + column * row * 3) % 10;
    }

    static bool InWestGap(double y0)
    {
        foreach (double[] gap in WestGaps)
            if (y0 + GraveWidth + 16 > gap[0] && y0 - 16 < gap[1]) return true;
        return false;
    }

    // A straight piece of the fence from x0 to x1: a curb of limestone, on it bars of rusty iron every 16 with a spear point
    // on each, held by two rails, and posts of limestone every 4 m with a pyramid on top. FenceHeight is the top of the
    // bars above the ground, the points rise 8 higher.
    static void AddFence(List<LevelBuilder.Brush> brushes, double x0, double x1)
    {
        LevelBuilder.TextureChooser iron = LevelBuilder.All(RustyIron), limestone = LevelBuilder.All(Limestone);
        double curbTop = Ground + 8, top = Ground + FenceHeight;
        brushes.Add(LevelBuilder.Box(x0, FenceY - 8, Ground, x1, FenceY + 8, curbTop, limestone));
        foreach (double z in new double[] { curbTop + 8, top - 12 })
            brushes.Add(LevelBuilder.Box(x0 + 8, FenceY - 3, z, x1 - 8, FenceY + 3, z + 3, iron));

        // The posts: at both ends and every 128 between them; the bars fill the gaps between the posts. (The rails end
        // inside the end posts, so their ends do not lie in the planes of the faces of the posts.)
        List<double> posts = new List<double>();
        for (double x = x0; x < x1 - 64; x += 128) posts.Add(x);
        posts.Add(x1 - 16);
        foreach (double x in posts)
        {
            brushes.Add(LevelBuilder.Box(x, FenceY - 8, curbTop, x + 16, FenceY + 8, top + 8, limestone));
            brushes.Add(LevelBuilder.Pyramid(x - 2, FenceY - 10, x + 18, FenceY + 10, top + 8, top + 20, limestone));
        }
        for (int p = 0; p + 1 < posts.Count; p++)
            for (double x = posts[p] + 24; x < posts[p + 1] - 4; x += 16)
            {
                brushes.Add(LevelBuilder.Box(x - 2, FenceY - 2, curbTop, x + 2, FenceY + 2, top, iron));
                brushes.Add(LevelBuilder.Pyramid(x - 3, FenceY - 3, x + 3, FenceY + 3, top, top + 8, iron));
            }
    }

    // The gate: two tall posts of limestone with a cap and a knob, an iron arch between them in two slanted beams with a
    // cross on its point, and two leaves of spear-pointed bars standing open, swung north into the graveyard.
    static void AddGate(List<LevelBuilder.Brush> brushes)
    {
        LevelBuilder.TextureChooser iron = LevelBuilder.All(RustyIron), limestone = LevelBuilder.All(Limestone);
        double postTop = Ground + 88, middle = (GateLeft + GateRight) / 2, archTop = postTop + 32;
        foreach (double x in new double[] { GateLeft - 24, GateRight })
        {
            brushes.Add(LevelBuilder.Box(x, FenceY - 12, Ground, x + 24, FenceY + 12, postTop, limestone));
            brushes.Add(LevelBuilder.Box(x - 2, FenceY - 14, postTop, x + 26, FenceY + 14, postTop + 6, limestone));
            brushes.Add(LevelBuilder.Prism('z', Octagon(x + 12, FenceY, 8, 11), postTop + 6, postTop + 20, limestone));
        }
        brushes.Add(LevelBuilder.Beam('y', GateLeft - 4, postTop - 8, middle, archTop, 4, FenceY - 2, FenceY + 2, iron));
        brushes.Add(LevelBuilder.Beam('y', GateRight + 4, postTop - 8, middle, archTop, 4, FenceY - 2, FenceY + 2, iron));
        brushes.Add(LevelBuilder.Box(middle - 2, FenceY - 2, archTop - 4, middle + 2, FenceY + 2, archTop + 28, iron));
        brushes.Add(LevelBuilder.Box(middle - 10, FenceY - 2, archTop + 14, middle + 10, FenceY + 2, archTop + 18, iron));

        double top = Ground + FenceHeight;
        foreach (double x in new double[] { GateLeft, GateRight - 4 })
        {
            double y0 = FenceY + 12, y1 = y0 + (GateRight - GateLeft) / 2 - 4;
            foreach (double z in new double[] { Ground + 16, top - 12 })
                brushes.Add(LevelBuilder.Box(x, y0, z, x + 4, y1, z + 3, iron));
            for (double y = y0 + 6; y < y1 - 2; y += 12)
            {
                brushes.Add(LevelBuilder.Box(x, y - 2, Ground + 2, x + 4, y + 2, top, iron));
                brushes.Add(LevelBuilder.Pyramid(x - 1, y - 3, x + 5, y + 3, top, top + 8, iron));
            }
        }
    }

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

        // The fence on both sides of the gate, and the gate.
        AddFence(brushes, FenceWest, GateLeft - 24);
        AddFence(brushes, GateRight + 24, FenceEast);
        AddGate(brushes);

        // The two blocks of graves along the alley, their feet towards it: the west block faces east (heads at x
        // WestColumns), the east block west (feet at x EastColumns, heads 64 further east). The east one ends 5 m before
        // the mausoleum, a square in front of it.
        int row = 0;
        for (double y0 = FirstRow; y0 <= LastRow; y0 += RowStep, row++)
        {
            for (int c = 0; c < WestColumns.Length; c++)
                if (!InWestGap(y0)) AddGrave(brushes, WestColumns[c], y0 + GraveWidth / 2, 0, KindAt(c, row));
            for (int c = 0; c < EastColumns.Length; c++)
                if (y0 <= MausoleumSouth - 160)
                    AddGrave(brushes, EastColumns[c] + GraveLength, y0 + GraveWidth / 2, 2, KindAt(c + 2, row));
        }

        // The row behind the apse faces south, towards the loop: heads along the north parapet (y 1840), feet at
        // NorthRowY.
        int column = 0;
        for (double x = NorthRowWest; x <= NorthRowEast; x += 96, column++)
            AddGrave(brushes, x + GraveWidth / 2, NorthRowY + GraveLength, 3, KindAt(column, 17));

        // The old graves behind the fence (see Props.cs: the player sees them through the bars and the locked gate but
        // never reaches them), in two blocks on both sides of the apse, between the north wall of the nave (its plinth
        // ends at y 1328) and the gravel path behind the apse (from y 1624). They face north, towards that path: rows
        // with their heads at y 1352, 1440 and 1528, their feet 64 further north (the last at 1592). West of the apse
        // (its plinth starts at x 144) five columns;
        // east of the apse (its plinth ends at x 624) three, the last ending at x 800, short of the fence at 816. The
        // columns give the west sides of the graves (32 wide). Their kinds are picked from other columns and rows than
        // the graves in front, so the two parts of the graveyard do not repeat each other.
        double[] oldRows = { 1352, 1440, 1528 };
        double[][] oldColumns = { new double[] { -256, -96, -32, 32, 96 }, new double[] { 640, 704, 768 } };
        for (int r = 0; r < oldRows.Length; r++)
            for (int block = 0; block < oldColumns.Length; block++)
                for (int c = 0; c < oldColumns[block].Length; c++)
                    AddGrave(brushes, oldColumns[block][c] + GraveWidth / 2, oldRows[r], 1,
                             KindAt(c + 5 + block * 5, r + 20));

        // The mausoleum: a base of granite one step above the ground, reaching south under a portico; walls of dirty marble
        // with pilasters of limestone at the corners and the door in the south wall; in front of the door two octagonal
        // columns of limestone; a cornice of limestone around it all and a gabled roof of granite, its south end the
        // pediment with a cross of limestone. In the door a closed grate of rusty iron (too narrow to pass) with a cross in
        // its middle; inside a sarcophagus of granite with a lid of limestone, and two candles burnt out beside it (they
        // get their light, or not, with the lights of the level).
        double left = MausoleumLeft, right = MausoleumRight, south = MausoleumSouth, north = MausoleumNorth;
        double porticoSouth = south - 40, middle = (left + right) / 2;
        LevelBuilder.TextureChooser marble = LevelBuilder.All(Marble), limestone = LevelBuilder.All(Limestone);
        LevelBuilder.TextureChooser granite = LevelBuilder.All(Granite), rusty = LevelBuilder.All(RustyIron);
        brushes.Add(LevelBuilder.Box(left, porticoSouth, Ground, right, north, Floor, n => n.Z > 0.5 ? Limestone : Granite));
        brushes.Add(LevelBuilder.Box(DoorLeft - 32, porticoSouth - 16, Ground, DoorRight + 32, porticoSouth, Ground + 8,
                                     granite));
        brushes.Add(LevelBuilder.Box(left, south, Floor, left + Wall, north, WallTop, marble));
        brushes.Add(LevelBuilder.Box(right - Wall, south, Floor, right, north, WallTop, marble));
        brushes.Add(LevelBuilder.Box(left + Wall, north - Wall, Floor, right - Wall, north, WallTop, marble));
        brushes.Add(LevelBuilder.Box(left + Wall, south, Floor, DoorLeft, south + Wall, WallTop, marble));
        brushes.Add(LevelBuilder.Box(DoorRight, south, Floor, right - Wall, south + Wall, WallTop, marble));
        brushes.Add(LevelBuilder.Box(DoorLeft, south, DoorTop, DoorRight, south + Wall, WallTop, marble));
        foreach (double x in new double[] { left - 8, right - 24 })
            foreach (double y in new double[] { south - 8, north - 24 })
                brushes.Add(LevelBuilder.Box(x, y, Floor, x + 32, y + 32, WallTop, limestone));
        foreach (double x in new double[] { DoorLeft - 24, DoorRight + 24 })
        {
            double y = porticoSouth + 16;
            brushes.Add(LevelBuilder.Box(x - 14, y - 14, Floor, x + 14, y + 14, Floor + 8, limestone));
            brushes.Add(LevelBuilder.Prism('z', Octagon(x, y, 10, 14), Floor + 8, WallTop - 8, limestone));
            brushes.Add(LevelBuilder.Box(x - 14, y - 14, WallTop - 8, x + 14, y + 14, WallTop, limestone));
        }

        // The grate: bars every 12, two crossbars, and a cross of thicker bars in the middle above the upper crossbar.
        double grateY = south + Wall / 2;
        for (double x = DoorLeft + 8; x < DoorRight - 4; x += 12)
            brushes.Add(LevelBuilder.Box(x - 2, grateY - 2, Floor, x + 2, grateY + 2, DoorTop, rusty));
        foreach (double z in new double[] { Floor + 16, Floor + 64 })
            brushes.Add(LevelBuilder.Box(DoorLeft, grateY - 2, z - 2, DoorRight, grateY + 2, z + 2, rusty));
        brushes.Add(LevelBuilder.Box(middle - 3, grateY - 3, Floor + 64, middle + 3, grateY + 3, DoorTop, rusty));
        brushes.Add(LevelBuilder.Box(middle - 14, grateY - 3, Floor + 78, middle + 14, grateY + 3, Floor + 84, rusty));

        brushes.Add(LevelBuilder.Box(left - 8, porticoSouth - 8, WallTop, right + 8, north + 8, WallTop + 16, limestone));
        double roofBottom = WallTop + 16, roofTop = roofBottom + 0.6 * (middle - left + 16);
        brushes.Add(LevelBuilder.Prism('y', new double[] {
            left - 16, roofBottom, right + 16, roofBottom, middle, roofTop }, porticoSouth - 16, north + 16, granite));
        brushes.Add(LevelBuilder.Box(middle - 3, porticoSouth - 20, roofBottom + 8, middle + 3, porticoSouth - 16,
                                     roofBottom + 48, limestone));
        brushes.Add(LevelBuilder.Box(middle - 12, porticoSouth - 20, roofBottom + 30, middle + 12, porticoSouth - 16,
                                     roofBottom + 36, limestone));

        brushes.Add(LevelBuilder.Box(middle - 36, 1704, Floor, middle + 36, 1784, Floor + 8, granite));
        brushes.Add(LevelBuilder.Box(middle - 32, 1708, Floor + 8, middle + 32, 1780, Floor + 36, granite));
        brushes.Add(LevelBuilder.Box(middle - 34, 1706, Floor + 36, middle + 34, 1782, Floor + 42, limestone));

        return brushes;
    }

    // The light sources of the graveyard (see the boxes of their models in Abomination.fgd: an origin is the middle of
    // the model):
    //   - the candles beside the sarcophagus, burning: seen through the closed grate, they draw the player to the
    //     mausoleum, the end of the loop round the chapel (a way into the crypt later). They stand on the floor of the
    //     mausoleum (their origin is 4.1 above their foot);
    //   - lampposts along the east edge of the alley (x 1056..1152), their arms reaching west over it, between two rows of
    //     graves each (y 160, 544, 1312) and at the side path from the side door (y 928); and one north of the loop by
    //     the locked gate, its arm reaching south over the loop. A lamppost's model is 84.2 high (its origin 42.1 above
    //     the ground), and its post stands 10.4 behind its origin (World/LightSources.cpp): facing west, the post is at
    //     x 1168, 16 into the grass beside the alley and 32 from the east block of graves (x 1200);
    //   - two torches on the south faces of the posts of the gate (x 1032..1056 and 1152..1176, y -28..-4, 88 high), 2 m
    //     above the ground, facing the courtyard: a torch is 9.6 deep, so its origin is 4.8 out of the face;
    //   - lampposts in the closed part behind the fences, seen through the bars: three north of the gravel path behind
    //     the apse (y 1624..1672, from the locked gate west to x -96; their posts at y 1688), arms reaching south over
    //     it, the last one at its end.
    public static List<Dictionary<string, string>> Entities()
    {
        double middle = (MausoleumLeft + MausoleumRight) / 2, lamppostZ = Ground + 42.1, postX = 1168;
        List<Dictionary<string, string>> entities = new List<Dictionary<string, string>> {
            LevelBuilder.Entity("candles", middle - 48, 1744, Floor + 4.1),
            LevelBuilder.Entity("candles", middle + 48, 1744, Floor + 4.1) };
        foreach (double y in new double[] { 160, 544, 928, 1312 })
            entities.Add(LevelBuilder.Entity("lamppost", postX - 10.4, y, lamppostZ, "angle", "180"));
        entities.Add(LevelBuilder.Entity("lamppost", 1040, 1720 - 10.4, lamppostZ, "angle", "270"));
        foreach (double x in new double[] { GateLeft - 12, GateRight + 12 })
            entities.Add(LevelBuilder.Entity("torch", x, FenceY - 12 - 4.8, Ground + 64, "angle", "270"));
        foreach (double x in new double[] { -64, 352, 736 })
            entities.Add(LevelBuilder.Entity("lamppost", x, 1688 - 10.4, lamppostZ, "angle", "270"));
        return entities;
    }

    public static void Run(string mapPath)
    {
        List<LevelBuilder.Brush> brushes = Build();
        LevelBuilder.WriteLayer(mapPath, "Graveyard", brushes, null, Entities(), null);
        Console.WriteLine("Graveyard: " + brushes.Count + " brushes and " + Entities().Count + " entities written");
    }
}
