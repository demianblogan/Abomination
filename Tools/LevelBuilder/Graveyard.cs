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
    const string Stone = "Episode1/Pillar_MossyBlocks";
    const string Slab = "Episode1/Pillar_WetFlagstone";
    const string Blocks = "Episode1/Wall_MossyBlocks";
    const string IronBand = "Episode1/Trim_IronBand";
    const string Earth = "Episode1/Floor_GraveEarth";
    const string Granite = "Episode1/Stone_LichenGranite";
    const string Limestone = "Episode1/Stone_Limestone";
    const string RustyIron = "Episode1/Metal_RustyIron";
    const string Boards = "Episode1/Wood_WeatheredBoards";
    const string Headstone = "Episode1/Grave_Headstone";

    const double Ground = -48;

    // The fence along y FenceY, from the east wall of the chapel (its plinth, x FenceWest) to the east parapet; the gate
    // in it (x GateLeft..GateRight) is the south end of the alley.
    const double FenceY = -16, FenceWest = 816, FenceEast = 1404, FenceHeight = 48;
    const double GateLeft = 1056, GateRight = 1152;

    // The graves: rows every RowStep along y from FirstRow to LastRow; the x of their headstones in the block west of the
    // alley and in the block east of it. A grave is GraveLength along x (headstone and slab), GraveWidth along y.
    const double FirstRow = 96, LastRow = 1536, RowStep = 96, GraveLength = 64, GraveWidth = 32;
    static readonly double[] WestColumns = { 880, 968 };
    static readonly double[] EastColumns = { 1200, 1304 };

    // Where the west block stays free: the passage to the crypt (drawn by hand, out of the east wall) and the path from
    // the side door to the alley.
    static readonly double[][] WestGaps = { new double[] { 576, 832 }, new double[] { 864, 992 } };

    // The row behind the apse, along the north parapet: its y and the x of its headstones.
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

    // One grave with its head at x headX, from y y0. kind (0..9) picks how it looks:
    //   - what lies on it: a mound of earth with sloping sides, or (kinds 5, 8, 9) a ledger, a slab of granite;
    //   - what stands at its head: a headstone of granite with a rounded top and the picture of its face (kinds 5-7, 9),
    //     leaning north (2) or broken off (4); a cross of limestone on a little base (0, 8); a cross of rusty iron with
    //     its arms ending in knobs (1); a cross of weathered boards under a little gabled roof (3).
    static void AddGrave(List<LevelBuilder.Brush> brushes, double headX, double y0, int kind)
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

    // A straight piece of the fence from x0 to x1: iron bars every 16 between two rails.
    static void AddFence(List<LevelBuilder.Brush> brushes, double x0, double x1)
    {
        LevelBuilder.TextureChooser iron = LevelBuilder.All(IronBand);
        brushes.Add(LevelBuilder.Box(x0, FenceY - 2, Ground + 8, x1, FenceY + 2, Ground + 12, iron));
        brushes.Add(LevelBuilder.Box(x0, FenceY - 2, Ground + FenceHeight - 12, x1, FenceY + 2, Ground + FenceHeight - 8,
                                     iron));
        for (double x = x0 + 8; x < x1 - 4; x += 16)
            brushes.Add(LevelBuilder.Box(x - 2, FenceY - 2, Ground, x + 2, FenceY + 2, Ground + FenceHeight, iron));
    }

    public static List<LevelBuilder.Brush> Build()
    {
        List<LevelBuilder.Brush> brushes = new List<LevelBuilder.Brush>();
        LevelBuilder.TextureChooser stone = LevelBuilder.All(Stone), blocks = LevelBuilder.All(Blocks);
        LevelBuilder.TextureChooser iron = LevelBuilder.All(IronBand);

        // The fence and the gate: stone posts on both sides of the gate, the two leaves of bars standing open, swung
        // north into the graveyard against nothing (as the gate of the courtyard).
        AddFence(brushes, FenceWest, GateLeft - 16);
        AddFence(brushes, GateRight + 16, FenceEast);
        foreach (double x in new double[] { GateLeft - 16, GateRight })
            brushes.Add(LevelBuilder.Box(x, FenceY - 12, Ground, x + 16, FenceY + 12, Ground + 72, stone));
        foreach (double x in new double[] { GateLeft, GateRight - 4 })
        {
            double y0 = FenceY + 12, y1 = y0 + (GateRight - GateLeft) / 2;
            brushes.Add(LevelBuilder.Box(x, y0, Ground + 8, x + 4, y1, Ground + 12, iron));
            brushes.Add(LevelBuilder.Box(x, y0, Ground + FenceHeight - 12, x + 4, y1, Ground + FenceHeight - 8, iron));
            for (double y = y0 + 8; y < y1 - 4; y += 12)
                brushes.Add(LevelBuilder.Box(x, y - 2, Ground, x + 4, y + 2, Ground + FenceHeight, iron));
        }

        // The two blocks of graves along the alley.
        int row = 0;
        for (double y0 = FirstRow; y0 <= LastRow; y0 += RowStep, row++)
        {
            for (int c = 0; c < WestColumns.Length; c++)
                if (!InWestGap(y0)) AddGrave(brushes, WestColumns[c], y0, KindAt(c, row));
            for (int c = 0; c < EastColumns.Length; c++)
                AddGrave(brushes, EastColumns[c], y0, KindAt(c + 2, row));
        }

        // The row behind the apse.
        int column = 0;
        for (double x = NorthRowWest; x <= NorthRowEast; x += 96, column++)
            AddGrave(brushes, x, NorthRowY, KindAt(column, 17));

        // The mausoleum: a base one step above the ground, walls of stone with the door in the south one, a cornice and
        // a low gabled roof of stone. In the door a closed grate of iron bars (too narrow to pass), a step before it, and
        // inside a sarcophagus.
        double left = MausoleumLeft, right = MausoleumRight, south = MausoleumSouth, north = MausoleumNorth;
        brushes.Add(LevelBuilder.Box(left, south, Ground, right, north, Floor, n => n.Z > 0.5 ? Slab : Blocks));
        brushes.Add(LevelBuilder.Box(DoorLeft - 16, south - 16, Ground, DoorRight + 16, south, Floor, LevelBuilder.All(Slab)));
        brushes.Add(LevelBuilder.Box(left, south, Floor, left + Wall, north, WallTop, blocks));
        brushes.Add(LevelBuilder.Box(right - Wall, south, Floor, right, north, WallTop, blocks));
        brushes.Add(LevelBuilder.Box(left + Wall, north - Wall, Floor, right - Wall, north, WallTop, blocks));
        brushes.Add(LevelBuilder.Box(left + Wall, south, Floor, DoorLeft, south + Wall, WallTop, blocks));
        brushes.Add(LevelBuilder.Box(DoorRight, south, Floor, right - Wall, south + Wall, WallTop, blocks));
        brushes.Add(LevelBuilder.Box(DoorLeft, south, DoorTop, DoorRight, south + Wall, WallTop, blocks));
        double grateY = south + Wall / 2;
        for (double x = DoorLeft + 8; x < DoorRight - 4; x += 12)
            brushes.Add(LevelBuilder.Box(x - 2, grateY - 2, Floor, x + 2, grateY + 2, DoorTop, iron));
        foreach (double z in new double[] { Floor + 32, Floor + 64 })
            brushes.Add(LevelBuilder.Box(DoorLeft, grateY - 2, z - 2, DoorRight, grateY + 2, z + 2, iron));
        brushes.Add(LevelBuilder.Box(left - 8, south - 8, WallTop, right + 8, north + 8, WallTop + 16, blocks));
        double middle = (left + right) / 2;
        brushes.Add(LevelBuilder.Prism('y', new double[] {
            left - 16, WallTop + 16, right + 16, WallTop + 16, middle, WallTop + 16 + 0.6 * (middle - left + 16) },
            south - 16, north + 16, blocks));
        brushes.Add(LevelBuilder.Box(middle - 32, 1712, Floor, middle + 32, 1776, Floor + 32, LevelBuilder.All(Slab)));

        return brushes;
    }

    public static void Run(string mapPath)
    {
        List<LevelBuilder.Brush> brushes = Build();
        LevelBuilder.WriteLayer(mapPath, "Graveyard", brushes, null, null, null);
        Console.WriteLine("Graveyard: " + brushes.Count + " brushes written");
    }
}
