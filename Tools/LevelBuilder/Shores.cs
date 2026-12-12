using System;
using System.Collections.Generic;

// What stands at the shores of the lake (see Terrain.cs): for now the wooden piers of the town, where its people kept
// their boats. Each pier starts on the land, 3 m before the edge of the water, and runs straight out:
//
//        seen from above (along u):                    from the side:
//        land |  water                                  deck (planks on two stringers), level with the land at its root
//        =====|=================  <- a post of the        _________________________________ |  <- mooring post at the end
//        deck |                      mooring at the end   |  |      |      |      |      |  |
//        =====|=================                          posts down into the bed, every 3 m on both sides
//
// Every pier is built along u (out into the water) and v (across) and turned to its angle; the pieces are prisms of
// their corners, so a pier can point any way.
//
// Plan coordinates are meters (x east, y north); map units are 32 to the meter.
public static class Shores
{
    const string Floorboards = "Episode1/Floor_RottenPlanks";
    const string Planks = "Episode1/Wall_RottenPlanks";
    const string DarkBeams = "Episode1/Wood_DarkBeams";

    // The top of the decks: 2 m over the edge of the water, or higher where the land at the root of a pier is higher, so
    // the deck stands a little over it (the step up less than the 18 units a character climbs).
    const double LowestDeckTop = -64, DeckThickness = 8, OverLand = 8;

    // A pier is 2.5 m wide and reaches 12 m from its root; its posts are 10 units square, 3 m apart, and go down below
    // the deepest bed.
    const double Width = 80, Length = 384, Inland = 96, PostSize = 10, PostSpacing = 96, PostBottom = -320;

    // The piers: { x, y of the edge of the water, the direction out into the water in degrees (0 east, 90 north) },
    // meters. One on the south shore beside the square, the others round the lake in front of the houses to come (none
    // at the mouths of the rivers).
    static readonly double[][] Piers = {
        new double[] { 40, -60.8, 90 }, new double[] { 102, -40, 135 }, new double[] { 104.5, 76, 225 },
        new double[] { 2, 96, 270 }, new double[] { -87, 35, 0 }, new double[] { -77.5, -40, 30 } };

    public static List<LevelBuilder.Brush> Build()
    {
        List<LevelBuilder.Brush> brushes = new List<LevelBuilder.Brush>();
        foreach (double[] pier in Piers)
            AddPier(brushes, pier[0] * 32, pier[1] * 32, pier[2] * Math.PI / 180);
        return brushes;
    }

    // A pier from (x, y) on the edge of the water out along angle.
    static void AddPier(List<LevelBuilder.Brush> brushes, double x, double y, double angle)
    {
        // The axes of the pier: u out into the water, v across it (to the left of u).
        double ux = Math.Cos(angle), uy = Math.Sin(angle), vx = -uy, vy = ux;

        // A rectangle of the pier, from u0 to u1 along and v0 to v1 across, as corners of the map (x, y pairs).
        Func<double, double, double, double, double[]> rectangle = (u0, u1, v0, v1) => new double[] {
            x + ux * u0 + vx * v0, y + uy * u0 + vy * v0, x + ux * u1 + vx * v0, y + uy * u1 + vy * v0,
            x + ux * u1 + vx * v1, y + uy * u1 + vy * v1, x + ux * u0 + vx * v1, y + uy * u0 + vy * v1 };

        double start = -Inland, end = Length - Inland, half = Width / 2;
        double rootHeight = Math.Max(Terrain.Height(x + ux * start, y + uy * start), Terrain.Height(x, y));
        double deckTop = Math.Max(LowestDeckTop, Math.Ceiling(rootHeight) + OverLand);
        LevelBuilder.TextureChooser deck = n => n.Z > 0.5 ? Floorboards : Planks;
        LevelBuilder.TextureChooser beams = LevelBuilder.All(DarkBeams);

        // The deck, and under its edges two stringers of dark beams that carry it.
        brushes.Add(LevelBuilder.Prism('z', rectangle(start, end, -half, half), deckTop - DeckThickness, deckTop, deck));
        foreach (double side in new double[] { -half + 4, half - 4 })
            brushes.Add(LevelBuilder.Prism('z', rectangle(start, end, side - 6, side + 6), deckTop - DeckThickness - 12,
                                           deckTop - DeckThickness, beams));

        // The posts: along both edges every PostSpacing, from below the bed up to the stringers; at the far end two of
        // them go on up 1 m over the deck, to tie the boats to.
        for (double u = start + PostSize; u <= end - PostSize / 2; u += PostSpacing)
        {
            bool isLast = u + PostSpacing > end - PostSize / 2;
            double top = isLast ? deckTop + 32 : deckTop - DeckThickness - 12;
            double along = isLast ? end - PostSize : u;
            foreach (double side in new double[] { -half + 4, half - 4 })
                brushes.Add(LevelBuilder.Prism('z', rectangle(along - PostSize / 2, along + PostSize / 2,
                                                              side - PostSize / 2, side + PostSize / 2),
                                               PostBottom, top, beams));
        }
    }

    public static void Run(string mapPath)
    {
        List<LevelBuilder.Brush> brushes = Build();
        LevelBuilder.WriteLayer(mapPath, "Shores", brushes, null, null, null);
        Console.WriteLine("Shores: " + brushes.Count + " brushes written");
    }
}
