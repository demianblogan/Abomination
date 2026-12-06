using System;
using System.Collections.Generic;

// The graveyard of Chapel.map (see ChapelExpansion.html and DESIGN.md): east of the chapel and behind its apse, inside the
// parapet of the island. A low iron fence with an open gate closes it off from the courtyard; from the gate an alley
// runs north between two blocks of graves, the path from the side door of the chapel joins it, and behind the apse a
// strip stays free along one more row of graves, so the player can go round the chapel: courtyard, west path, behind the
// apse, graveyard, gate. In the north-east corner a mausoleum, its grate closed (a way into the crypt later).
//
// A grave is a slab of stone on the ground with a headstone at its west end (the dead lie facing east). Which graves
// have a cross instead, a leaning or a broken headstone, is picked by a fixed rule from their place, so every run of the
// builder makes the same graveyard.
public static class Graveyard
{
    const string Stone = "Episode1/Pillar_MossyBlocks";
    const string Slab = "Episode1/Pillar_WetFlagstone";
    const string Blocks = "Episode1/Wall_MossyBlocks";
    const string IronBand = "Episode1/Trim_IronBand";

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

    // One grave with its headstone at x headX, from y y0. kind (0..9) picks how it looks: 0-1 a cross, 2-3 a headstone
    // leaning east, 4 a broken headstone (half of it), the rest a whole headstone.
    static void AddGrave(List<LevelBuilder.Brush> brushes, double headX, double y0, int kind)
    {
        LevelBuilder.TextureChooser stone = LevelBuilder.All(Stone);
        double middle = y0 + GraveWidth / 2;
        brushes.Add(LevelBuilder.Box(headX + 8, y0, Ground, headX + GraveLength, y0 + GraveWidth, Ground + 8,
                                     LevelBuilder.All(Slab)));
        if (kind <= 1)
        {
            // A cross of stone: a post and an arm across, 2 m high.
            brushes.Add(LevelBuilder.Box(headX, middle - 4, Ground, headX + 8, middle + 4, Ground + 64, stone));
            brushes.Add(LevelBuilder.Box(headX, middle - 16, Ground + 36, headX + 8, middle + 16, Ground + 44, stone));
        }
        else if (kind <= 3)
        {
            // Leaning east: its top 8 further east than its foot, a parallelogram seen from the side.
            brushes.Add(LevelBuilder.Prism('y', new double[] {
                headX, Ground, headX + 8, Ground, headX + 16, Ground + 40, headX + 8, Ground + 40 },
                middle - 12, middle + 12, stone));
        }
        else
        {
            double height = kind == 4 ? 20 : 40;
            brushes.Add(LevelBuilder.Box(headX, middle - 12, Ground, headX + 8, middle + 12, Ground + height, stone));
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
