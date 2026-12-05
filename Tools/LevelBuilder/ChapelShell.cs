using System;
using System.Collections.Generic;

// The shell of the chapel of Chapel.map (see Build/Plans/Chapel.png): walls with pointed openings for the door, the
// windows and the passage to the crypt, a plinth, buttresses, gables, a gabled roof of shingles and its wooden trusses,
// iron grates in the windows, the door standing open. Inside, the chapel keeps everything drawn by hand: the floor, the
// pillars, the altar, the balcony, the stairs and the crypt.
//
// The room inside is x 0..768, y 0..1024 (24 x 32 m), the walls 32 thick around it and 320 high; the door is in the south
// wall (y < 0), the altar at the north.
public static class ChapelShell
{
    const string Blocks = "Episode1/Wall_MossyBlocks";
    const string Plaster = "Episode1/Wall_CrackedPlaster";
    const string IronBand = "Episode1/Trim_IronBand";
    const string Arches = "Episode1/Trim_Arches";
    const string Planks = "Episode1/Wall_RottenPlanks";
    const string Shingles = "Episode1/Roof_Shingles";

    // The room inside, the thickness of the walls, their height, the ground outside.
    const double Width = 768, Length = 1024, Wall = 32, Height = 320, Ground = -48;

    // The roof: its underside rises Pitch units per unit across, from the inner top edge of the long walls (x 0 and 768,
    // z 320) to the ridge over the middle; it is Thickness thick (measured upwards) and overhangs the walls.
    const double Pitch = 0.75, RoofThickness = 20, Overhang = 48;
    const double Ridge = Height + Pitch * Width / 2;

    // A pointed opening in a wall: from along0 to along1, from bottom up to springing straight, then Steps steps of
    // StepHeight, each narrower on both sides (the pixel arch of the concept art).
    class Opening
    {
        public double Along0, Along1, Bottom, Springing;
        public int Steps = 3;
        public bool HasGrate = true;
        public double StepHeight = 16;
        public double Top { get { return Springing + Steps * StepHeight; } }

        // How much of each side is closed at height z: 0 below the springing, then more with every step; -1 above the top.
        public double Inset(double z)
        {
            if (z < Bottom || z >= Top) return -1;
            if (z < Springing) return 0;
            int step = (int)((z - Springing) / StepHeight);
            return (Along1 - Along0) / 2 / (Steps + 1) * (step + 1);
        }
    }

    // The texture a wall shows inside at height z: the bands of the room drawn by hand.
    static string InsideBand(double z)
    {
        if (z < 32) return IronBand;
        if (z < 176) return Blocks;
        if (z < 208) return Arches;
        return Plaster;
    }

    // A straight wall: thickness from t0 to t1 across, from a0 to a1 along, from z0 to z1. alongX: the wall runs along x
    // (south and north) or along y (west and east). insideSign: which way the room is, across the wall (+1 or -1). The wall
    // is cut into layers at every height where something changes (a band of texture, an opening, a step of an arch), and
    // every layer into the pieces between the openings.
    static void AddWall(List<LevelBuilder.Brush> brushes, bool alongX, double t0, double t1, double a0, double a1, double z0,
                        double z1, int insideSign, List<Opening> openings)
    {
        SortedSet<double> heights = new SortedSet<double> { z0, z1, 32, 176, 208 };
        foreach (Opening o in openings)
        {
            heights.Add(o.Bottom); heights.Add(o.Springing);
            for (int s = 1; s <= o.Steps; s++) heights.Add(o.Springing + s * o.StepHeight);
        }
        List<double> levels = new List<double>();
        foreach (double h in heights) if (h >= z0 && h <= z1) levels.Add(h);

        for (int l = 0; l + 1 < levels.Count; l++)
        {
            double za = levels[l], zb = levels[l + 1];
            string band = InsideBand(za);
            LevelBuilder.TextureChooser texture = n =>
            {
                double across = alongX ? n.Y : n.X;
                return across * insideSign > 0.5 ? band : Blocks;
            };

            // The pieces of this layer: from a0 to a1 without the openings at this height.
            List<double[]> closed = new List<double[]>();
            foreach (Opening o in openings)
            {
                double inset = o.Inset(za);
                if (inset >= 0) closed.Add(new double[] { o.Along0 + inset, o.Along1 - inset });
            }
            closed.Sort((p, q) => p[0].CompareTo(q[0]));
            double start = a0;
            foreach (double[] gap in closed)
            {
                if (gap[0] > start) brushes.Add(Piece(alongX, t0, t1, start, gap[0], za, zb, texture));
                start = Math.Max(start, gap[1]);
            }
            if (a1 > start) brushes.Add(Piece(alongX, t0, t1, start, a1, za, zb, texture));
        }

        foreach (Opening o in openings)
        {
            if (!o.HasGrate) continue;

            // The sill: a ledge under the window, sticking out a little on both sides.
            brushes.Add(Piece(alongX, t0 - 8, t1 + 8, o.Along0 - 8, o.Along1 + 8, o.Bottom - 8, o.Bottom, LevelBuilder.All(Blocks)));

            // The grate in the middle of the wall: upright bars every 24 units, each as high as the arch lets it, and
            // a crossbar every 48 units up to the springing.
            double middle = (t0 + t1) / 2;
            LevelBuilder.TextureChooser iron = LevelBuilder.All(IronBand);
            for (double a = o.Along0 + 24; a < o.Along1 - 1; a += 24)
            {
                double top = o.Springing;
                for (int s = 0; s < o.Steps; s++)
                {
                    double inset = (o.Along1 - o.Along0) / 2 / (o.Steps + 1) * (s + 1);
                    if (a - 2 > o.Along0 + inset && a + 2 < o.Along1 - inset) top = o.Springing + (s + 1) * o.StepHeight;
                }
                brushes.Add(Piece(alongX, middle - 2, middle + 2, a - 2, a + 2, o.Bottom, top, iron));
            }
            for (double z = o.Bottom + 48; z < o.Springing; z += 48)
                brushes.Add(Piece(alongX, middle - 2, middle + 2, o.Along0, o.Along1, z - 2, z + 2, iron));
        }
    }

    static LevelBuilder.Brush Piece(bool alongX, double t0, double t1, double a0, double a1, double z0, double z1,
                                    LevelBuilder.TextureChooser texture)
    {
        return alongX ? LevelBuilder.Box(a0, t0, z0, a1, t1, z1, texture) : LevelBuilder.Box(t0, a0, z0, t1, a1, z1, texture);
    }

    static Opening Window(double along0, double bottom)
    {
        return new Opening { Along0 = along0, Along1 = along0 + 96, Bottom = bottom, Springing = 256 };
    }

    public static List<LevelBuilder.Brush> Build()
    {
        List<LevelBuilder.Brush> brushes = new List<LevelBuilder.Brush>();
        LevelBuilder.TextureChooser blocks = LevelBuilder.All(Blocks), planks = LevelBuilder.All(Planks);

        // Walls. The south and north walls run the whole width with the corners; the west and east ones fit between them.
        AddWall(brushes, true, -Wall, 0, -Wall, Width + Wall, 0, Height, +1, new List<Opening> {
            new Opening { Along0 = 352, Along1 = 416, Bottom = 0, Springing = 128, HasGrate = false } });
        AddWall(brushes, true, Length, Length + Wall, -Wall, Width + Wall, 0, Height, -1, new List<Opening> { Window(336, 112) });
        AddWall(brushes, false, -Wall, 0, 0, Length, 0, Height, +1, new List<Opening> { Window(240, 176), Window(464, 176) });
        AddWall(brushes, false, Width, Width + Wall, 0, Length, 0, Height, -1, new List<Opening> {
            Window(240, 112), Window(464, 112),
            new Opening { Along0 = 640, Along1 = 768, Bottom = 0, Springing = 160, Steps = 0, HasGrate = false } });

        // The door stands open: two leaves of planks turned inside against the walls of the doorway.
        brushes.Add(LevelBuilder.Box(344, 0, 0, 352, 64, 128, planks));
        brushes.Add(LevelBuilder.Box(416, 0, 0, 424, 64, 128, planks));

        // The foundation under the walls and the floor, down to the ground outside, and the plinth: a wider base around the
        // walls (not in the doorway, nor where the crypt passage leaves the east wall).
        brushes.Add(LevelBuilder.Box(-Wall, -Wall, Ground, Width + Wall, Length + Wall, -16, blocks));
        brushes.Add(LevelBuilder.Box(-48, -48, Ground, 352, -Wall, 32, blocks));
        brushes.Add(LevelBuilder.Box(416, -48, Ground, Width + 48, -Wall, 32, blocks));
        brushes.Add(LevelBuilder.Box(-48, Length + Wall, Ground, Width + 48, Length + 48, 32, blocks));
        brushes.Add(LevelBuilder.Box(-48, -Wall, Ground, -Wall, Length + Wall, 32, blocks));
        brushes.Add(LevelBuilder.Box(Width + Wall, -Wall, Ground, Width + 48, 608, 32, blocks));
        brushes.Add(LevelBuilder.Box(Width + Wall, 800, Ground, Width + 48, Length + Wall, 32, blocks));

        // Buttresses: stone piers against the long walls between the windows, their tops sloping down away from the wall.
        foreach (double y in new double[] { 96, 368, 592, 832 })
        {
            brushes.Add(LevelBuilder.Box(-96, y, Ground, -Wall, y + 64, 256, blocks));
            brushes.Add(LevelBuilder.Prism('y', new double[] { -96, 256, -Wall, 256, -Wall, 288 }, y, y + 64, blocks));
        }
        foreach (double y in new double[] { 96, 368, 864 })
        {
            brushes.Add(LevelBuilder.Box(Width + Wall, y, Ground, Width + 96, y + 64, 256, blocks));
            brushes.Add(LevelBuilder.Prism('y', new double[] { Width + 96, 256, Width + Wall, 256, Width + Wall, 288 }, y, y + 64, blocks));
        }

        // Gables: the triangles of the south and north walls up to the ridge, under the roof. Their sloped edges follow
        // the underside of the roof (z = 320 + Pitch * x on the west side), so the roof covers them exactly.
        double eaveZ = Height - Pitch * Wall;
        double[] gable = { -Wall, eaveZ, Width + Wall, eaveZ, Width / 2, Ridge };
        LevelBuilder.TextureChooser southGable = n => n.Y > 0.5 ? Plaster : Blocks;
        LevelBuilder.TextureChooser northGable = n => n.Y < -0.5 ? Plaster : Blocks;
        brushes.Add(LevelBuilder.Prism('y', gable, -Wall, 0, southGable));
        brushes.Add(LevelBuilder.Prism('y', gable, Length, Length + Wall, northGable));

        // The roof: two slopes from the eaves to the ridge, shingles outside, planks inside, overhanging every wall.
        LevelBuilder.TextureChooser roof = n => n.Z > 0.3 ? Shingles : Planks;
        double eaveX = -Wall - Overhang, eaveUnderside = Height + Pitch * eaveX;
        brushes.Add(LevelBuilder.Prism('y', new double[] {
            eaveX, eaveUnderside, Width / 2, Ridge, Width / 2, Ridge + RoofThickness, eaveX, eaveUnderside + RoofThickness },
            -Wall - Overhang, Length + Wall + Overhang, roof));
        brushes.Add(LevelBuilder.Prism('y', new double[] {
            Width - eaveX, eaveUnderside, Width / 2, Ridge, Width / 2, Ridge + RoofThickness, Width - eaveX, eaveUnderside + RoofThickness },
            -Wall - Overhang, Length + Wall + Overhang, roof));

        // Trusses of wood, one over each pair of pillars and one near each end: a tie beam lying on the walls, a king post
        // up to the ridge, two struts from the foot of the post up to the purlins.
        foreach (double y in new double[] { 96, 320, 640, 928 })
        {
            brushes.Add(LevelBuilder.Box(-16, y - 12, Height, Width + 16, y + 12, Height + 24, planks));
            brushes.Add(LevelBuilder.Box(Width / 2 - 12, y - 12, Height + 24, Width / 2 + 12, y + 12, Ridge, planks));
            brushes.Add(LevelBuilder.Beam('y', Width / 2, Height + 40, 208, 448, 16, y - 8, y + 8, planks));
            brushes.Add(LevelBuilder.Beam('y', Width / 2, Height + 40, Width - 208, 448, 16, y - 8, y + 8, planks));
        }

        // Along the roof: the ridge beam and a purlin on each slope, from gable to gable.
        brushes.Add(LevelBuilder.Box(Width / 2 - 12, 0, Ridge - 24, Width / 2 + 12, Length, Ridge, planks));
        brushes.Add(LevelBuilder.Box(192, 0, 444, 224, Length, 476, planks));
        brushes.Add(LevelBuilder.Box(Width - 224, 0, 444, Width - 192, Length, 476, planks));

        return brushes;
    }

    // Which brushes of the world drawn by hand the shell replaces: the old walls (lying within one of the four wall slabs,
    // up to the old top), the pictures of the door and the windows on them, and the sky that was the ceiling.
    public static bool IsReplaced(double minX, double maxX, double minY, double maxY, double minZ, double maxZ, HashSet<string> textures)
    {
        if (textures.Contains("Common/Sky") && minZ >= 319) return true;
        if (minZ < -1 || maxZ > 322) return false;
        bool inWest = minX >= -34 && maxX <= 2, inEast = minX >= 766 && maxX <= 802;
        bool inSouth = minY >= -34 && maxY <= 2, inNorth = minY >= 1022 && maxY <= 1058;
        return inWest || inEast || inSouth || inNorth;
    }

    public static void Run(string mapPath)
    {
        List<LevelBuilder.Brush> brushes = Build();
        int removed = LevelBuilder.WriteLayer(mapPath, "Chapel shell", brushes, IsReplaced, null, null);
        Console.WriteLine("Chapel shell: " + brushes.Count + " brushes written, " + removed + " brushes of the world replaced");
    }
}
