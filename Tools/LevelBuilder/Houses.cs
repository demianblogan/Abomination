using System;
using System.Collections.Generic;
using System.IO;

// The nine houses of the town (see Build/Plans/LevelExpansion.html): three of one storey (A1..A3), three of two (B1..B3),
// three of three (C1..C3). Every house is built of brushes in its own frame and then turned and moved to its place
// along a street (LevelBuilder.Rotated), so the same template stands at any angle:
//
//          back (y = depth)
//        +-----------------+
//        |                 |      x along the street, 0..width
//        |      house      |      y from the front (0) to the back
//        |                 |      z up from the floor (0); a plinth of stone goes 3 m below it, so a house on a slope
//        +-----------------+      does not stand on air
//          front (y = 0), facing the street (-y)
//
// The houses are solid: nobody goes in. Their walls are bodies of one brush per storey; windows, shutters and doors are
// thin brushes 2 units in front of them, with a picture laid on (Window_House, Shutter_Planks, Door_Planks). Faces nobody
// sees (the tops of the storeys under the roof, the bottom on the plinth) are of nodraw.
//
// The roof is a gable over the top storey (see AddRoof): a triangle of the wall between the walls, and two slabs of
// thatch, slate or shingles on it, reaching past the walls on every side (the eaves).
public static partial class Houses
{
    const string NoDraw = "Common/NoDraw";
    const string Logs = "Episode1/Wall_Logs", HalfTimber = "Episode1/Wall_HalfTimber", Daub = "Episode1/Wall_Daub";
    const string Ashlar = "Episode1/Wall_WeatheredAshlar", Rubble = "Episode1/Stone_DarkPlinth";
    const string Blocks = "Episode1/Wall_MossyBlocks", Brick = "Episode1/Wall_MossyBrick";
    const string Thatch = "Episode1/Roof_Thatch", Slate = "Episode1/Roof_Slate", Shingles = "Episode1/Roof_Shingles";
    const string Shutter = "Episode1/Shutter_Planks", Door = "Episode1/Door_Planks";
    const string Gate = "Episode1/Door_Leaf";

    // The windows: whole, a few panes knocked out, most of them gone; a window takes one of them at random.
    static readonly string[] Windows = { "Episode1/Window_House", "Episode1/Window_HouseCracked",
                                         "Episode1/Window_HouseBroken" };
    // A few of the whole windows have a light inside, left burning through the night: they glow (its _Emissive map),
    // but throw no light out (hundreds of lights would be too many).
    const string LitWindow = "Episode1/Window_HouseLit";
    const double LitWindowChance = 0.06;
    const string Beams = "Episode1/Wood_DarkBeams", Boards = "Episode1/Wood_WeatheredBoards";
    const string Planks = "Episode1/Wall_RottenPlanks", Plinth = "Episode1/Stone_DarkPlinth";

    // A storey is 3 m; a window 1 x 1.5 m, its sill 0.9 m over the floor; a door 1.25 x 2.25 m.
    const double Storey = 96, WindowWidth = 32, WindowHeight = 48, SillHeight = 28, DoorWidth = 40, DoorHeight = 72;

    // The names of the templates, for the placing code and the preview.
    public static readonly string[] Templates = { "A1", "A2", "A3", "B1", "B2", "B3", "C1", "C2", "C3" };

    // The width (along the street) and depth of a template, map units.
    public static double[] Size(string template)
    {
        double[] outbuilding = OutbuildingSize(template);
        if (outbuilding != null) return outbuilding;
        switch (template)
        {
            case "A1": return new double[] { 224, 192 };
            case "A2": return new double[] { 192, 160 };
            case "A3": return new double[] { 176, 160 };
            case "B1": return new double[] { 224, 224 };
            case "B2": return new double[] { 256, 224 };
            case "B3": return new double[] { 224, 192 };
            case "C1": return new double[] { 160, 256 };
            case "C2": return new double[] { 320, 256 };
            default: return new double[] { 352, 256 };
        }
    }

    // A house of the template, turned by angle degrees (its front then faces angle - 90 degrees: with angle 0 it faces
    // south) and moved so the middle of its front stands at (x, y), its floor at z. seed varies the shutters (open or
    // closed) and which side the door is on.
    public static List<LevelBuilder.Brush> Build(string template, double x, double y, double z, double angle, int seed)
    {
        double[] size = Size(template);
        House house = new House(size[0], size[1], seed);
        if (!BuildOutbuilding(template, house))
        switch (template)
        {
            case "A1": BuildA1(house); break;
            case "A2": BuildA2(house); break;
            case "A3": BuildA3(house); break;
            case "B1": BuildB1(house); break;
            case "B2": BuildB2(house); break;
            case "B3": BuildB3(house); break;
            case "C1": BuildC1(house); break;
            case "C2": BuildC2(house); break;
            default: BuildC3(house); break;
        }
        return Place(house, x, y, z, angle);
    }

    // From the frame of the house: its front middle (width / 2, 0) to the origin, then turned and moved.
    static List<LevelBuilder.Brush> Place(House house, double x, double y, double z, double angle)
    {
        foreach (LevelBuilder.Brush brush in house.Brushes)
        {
            LevelBuilder.Rotated(brush, 0, -house.Width / 2, 0, 0);
            LevelBuilder.Rotated(brush, angle, x, y, z);
        }
        return house.Brushes;
    }

    // A house of the backdrop, seen only from afar (beyond the rivers, on the hills): the same shape as the template, its
    // storeys, the jetties and the roof, but none of the small parts (windows, doors, beams, chimneys): about 8 brushes
    // instead of 40 to 70.
    public static List<LevelBuilder.Brush> BuildSimple(string template, double x, double y, double z, double angle)
    {
        double[] size = Size(template);
        House house = new House(size[0], size[1], 0);
        double w = house.Width, d = house.Depth;
        // { wall, height, jetty } of every storey from the ground up; the roof, its pitch, whether its ridge runs along x.
        string[] walls;
        double[] heights, jetties;
        string roof;
        double pitch;
        bool alongX = true;
        switch (template)
        {
            case "A1": walls = new[] { Logs }; heights = new double[] { 88 }; jetties = new double[] { 0 };
                roof = Thatch; pitch = 1.2; break;
            case "A2": walls = new[] { Rubble }; heights = new double[] { 96 }; jetties = new double[] { 0 };
                roof = Slate; pitch = 0.85; break;
            case "A3": walls = new[] { Daub }; heights = new double[] { 80 }; jetties = new double[] { 0 };
                roof = Thatch; pitch = 1.1; break;
            case "B1": walls = new[] { Ashlar, HalfTimber }; heights = new double[] { 96, 96 };
                jetties = new double[] { 0, 24 };
                roof = Shingles; pitch = 1.0; break;
            case "B2": walls = new[] { Ashlar }; heights = new double[] { 192 }; jetties = new double[] { 0 };
                roof = Slate; pitch = 0.8; break;
            case "B3": walls = new[] { Ashlar, Daub }; heights = new double[] { 96, 96 }; jetties = new double[] { 0, 12 };
                roof = Slate; pitch = 0.85; break;
            case "C1": walls = new[] { Ashlar, HalfTimber, HalfTimber }; heights = new double[] { 96, 96, 96 };
                jetties = new double[] { 0, 16, 32 }; roof = Shingles; pitch = 1.5; alongX = false; break;
            case "C2": walls = new[] { Blocks }; heights = new double[] { 288 }; jetties = new double[] { 0 };
                roof = Slate; pitch = 0.9; break;
            case "Shed": walls = new[] { Planks }; heights = new double[] { 64 }; jetties = new double[] { 0 };
                roof = Shingles; pitch = 0.6; break;
            default: walls = new[] { Ashlar, HalfTimber, HalfTimber }; heights = new double[] { 96, 96, 96 };
                jetties = new double[] { 0, 16, 32 }; roof = Shingles; pitch = 1.0; break;
        }
        AddPlinth(house, 0);
        double z0 = 8;
        for (int k = 0; k < walls.Length; k++)
        {
            house.Add(LevelBuilder.Box(0, -jetties[k], z0, w, d, z0 + heights[k],
                                       Sides(walls[k], NoDraw, k > 0 ? Beams : NoDraw)));
            z0 += heights[k];
        }
        double front = -jetties[walls.Length - 1];
        AddRoof(house, 0, front, w, d, z0, alongX, pitch, 8, 16, roof, walls[walls.Length - 1]);
        return Place(house, x, y, z, angle);
    }

    // ---------- the parts ----------

    class House
    {
        public double Width, Depth;
        public Random Random;
        public List<LevelBuilder.Brush> Brushes = new List<LevelBuilder.Brush>();
        public House(double width, double depth, int seed) { Width = width; Depth = depth; Random = new Random(seed); }
        public void Add(LevelBuilder.Brush brush) { Brushes.Add(brush); }
    }

    // A face chooser: walls one texture, the top and the bottom another.
    static LevelBuilder.TextureChooser Sides(string side, string top, string bottom)
    {
        return n => n.Z > 0.5 ? top : n.Z < -0.5 ? bottom : side;
    }

    // The plinth: stone from 6 m below the floor (a house on a slope stands on it on its low side) to a quarter meter
    // above it, 4 wider than the walls on every side.
    static void AddPlinth(House house, double front)
    {
        house.Add(LevelBuilder.Box(-4, front - 4, -192, house.Width + 4, house.Depth + 4, 8, Sides(Plinth, Plinth, NoDraw)));
    }

    // A storey: a body from z0 to z0 + height over y front..depth; its top under the next storey or the roof is nodraw,
    // its bottom wood where it hangs over the storey below (a jetty), nodraw elsewhere. Such a storey (of timber, on
    // stone or on the storey below) stands on a sole plate: a beam round its foot, 2 out from its walls, as the frame of
    // a timber house stands on its sill.
    static void AddStorey(House house, double z0, double height, double front, string wall, bool bottomShows)
    {
        house.Add(LevelBuilder.Box(0, front, z0, house.Width, house.Depth, z0 + height,
                                   Sides(wall, NoDraw, bottomShows ? Beams : NoDraw)));
        if (bottomShows)
            house.Add(LevelBuilder.Box(-2, front - 2, z0, house.Width + 2, house.Depth + 2, z0 + 8,
                                       Sides(Beams, NoDraw, Beams)));
    }

    // A picture on the front (atBack false) or the back wall: a brush 2 thick in front of the wall at wallY, from x0 to
    // x0 + width and z0 to z0 + height, the picture fitted to it at scale (units per pixel; one for each axis in the
    // second form), its edges of wood.
    static void AddPicture(House house, string texture, double wallY, bool atBack, double x0, double z0, double width,
                           double height, double scale)
    {
        AddPicture(house, texture, wallY, atBack, x0, z0, width, height, scale, scale);
    }

    static void AddPicture(House house, string texture, double wallY, bool atBack, double x0, double z0, double width,
                           double height, double scaleU, double scaleV)
    {
        double y0 = atBack ? wallY : wallY - 2, y1 = atBack ? wallY + 2 : wallY;
        LevelBuilder.Brush brush = LevelBuilder.Box(x0, y0, z0, x0 + width, y1, z0 + height, LevelBuilder.All(Beams));
        foreach (LevelBuilder.Face face in brush.Faces)
        {
            if (Math.Abs(face.Normal.Y) < 0.5) continue;
            // The face against the wall: never seen.
            if ((face.Normal.Y > 0) != atBack) { face.Texture = NoDraw; continue; }
            // The axes of the face (see LevelBuilder.TextureAxes): U along x, V down z. Pixel 0 at x0 and at the top.
            face.Texture = texture;
            face.ScaleU = scaleU;
            face.ScaleV = scaleV;
            face.OffsetU = -x0 / scaleU;
            face.OffsetV = (z0 + height) / scaleV;
        }
        house.Add(brush);
    }

    // A picture on the right wall (x = width), as AddPicture: from y0 to y0 + width along the wall and z0 to z0 + height.
    // The axes of a face facing x (see LevelBuilder.TextureAxes): U along y, V down z.
    static void AddSidePicture(House house, string texture, double y0, double z0, double width, double height, double scale)
    {
        double x = house.Width;
        LevelBuilder.Brush brush = LevelBuilder.Box(x, y0, z0, x + 2, y0 + width, z0 + height, LevelBuilder.All(Beams));
        foreach (LevelBuilder.Face face in brush.Faces)
        {
            if (face.Normal.X < -0.5) face.Texture = NoDraw;
            if (face.Normal.X < 0.5) continue;
            face.Texture = texture;
            face.ScaleU = scale;
            face.ScaleV = scale;
            face.OffsetU = -y0 / scale;
            face.OffsetV = (z0 + height) / scale;
        }
        house.Add(brush);
    }

    // A window with its sill, and shutters: both open against the wall beside it, or both closed over it.
    static void AddWindow(House house, double wallY, bool atBack, double x0, double z0)
    {
        bool closed = house.Random.NextDouble() < 0.35;
        double glass = house.Random.NextDouble();
        string window = glass < LitWindowChance ? LitWindow : Windows[glass < 0.35 ? 0 : glass < 0.75 ? 1 : 2];
        AddPicture(house, closed ? Shutter : window, wallY, atBack, x0, z0, WindowWidth, WindowHeight, 0.5);
        double out1 = atBack ? wallY : wallY - 4, out2 = atBack ? wallY + 4 : wallY;
        house.Add(LevelBuilder.Box(x0 - 4, out1, z0 - 4, x0 + WindowWidth + 4, out2, z0, AgainstWall(atBack)));
        if (!closed && house.Random.NextDouble() < 0.8)
        {
            // The leaves of an open shutter: half the picture each, against the wall on both sides.
            AddPicture(house, Shutter, wallY, atBack, x0 - WindowWidth / 2 - 2, z0, WindowWidth / 2, WindowHeight, 0.5);
            AddPicture(house, Shutter, wallY, atBack, x0 + WindowWidth + 2, z0, WindowWidth / 2, WindowHeight, 0.5);
        }
    }

    // Dark wood on a brush lying against a front (atBack false) or back wall, nodraw on its face against the wall.
    static LevelBuilder.TextureChooser AgainstWall(bool atBack)
    {
        return n => Math.Abs(n.Y) > 0.5 && (n.Y > 0) != atBack ? NoDraw : Beams;
    }

    // A row of windows along a wall of a storey: as many as fit with 1.5 m of wall around each, evenly spread, leaving out
    // the place of the door (skipX0..skipX1).
    static void AddWindows(House house, double wallY, bool atBack, double floor, double skipX0, double skipX1)
    {
        int count = Math.Max(1, (int)Math.Floor((house.Width - 32) / 80));
        double spacing = house.Width / count;
        for (int i = 0; i < count; i++)
        {
            double x0 = spacing * (i + 0.5) - WindowWidth / 2;
            if (x0 + WindowWidth + 20 > skipX0 && x0 - 20 < skipX1) continue;
            AddWindow(house, wallY, atBack, x0, floor + SillHeight);
        }
    }

    // A door in the front wall at x0, with a lintel of wood over it and a step of stone before it; returns its x0.
    static double AddDoor(House house, double wallY, double x0, double floor)
    {
        AddPicture(house, Door, wallY, false, x0, floor, DoorWidth, DoorHeight, 1);
        house.Add(LevelBuilder.Box(x0 - 6, wallY - 4, floor + DoorHeight, x0 + DoorWidth + 6, wallY, floor + DoorHeight + 8,
                                   AgainstWall(false)));
        house.Add(LevelBuilder.Box(x0 - 8, wallY - 20, floor - 8, x0 + DoorWidth + 8, wallY, floor + 4,
                                   Sides(Plinth, Plinth, NoDraw)));
        return x0;
    }

    // Where the door goes: off the middle, left or right by the seed.
    static double DoorX(House house)
    {
        return house.Random.NextDouble() < 0.5 ? house.Width * 0.3 - DoorWidth / 2 : house.Width * 0.7 - DoorWidth / 2;
    }

    // A gable roof over the walls x0..x1, y0..y1 from z (the top of the walls). alongX: the ridge runs along x (the eaves
    // face the street), else along y (the gable faces the street). pitch is the rise per run, thickness the slab,
    // overhang how far it reaches past the walls.
    //
    //                 ridge
    //                 /\           the gable: a triangle of wall from the walls up to the ridge, its slopes nodraw;
    //       slab --> //\\ <-- slab  on each slope a slab of roof, thickness thick (straight up), from the ridge down
    //               // g \\         past the wall by overhang;
    //    ----------//-----\\------  its underside, seen under the eaves, of dark wood
    //         wall |       | wall
    static void AddRoof(House house, double x0, double y0, double x1, double y1, double z, bool alongX, double pitch,
                        double thickness, double overhang, string roof, string gable)
    {
        // In the plane across the ridge: a runs across (y if the ridge is along x), from a0 to a1; the ridge over the
        // middle. The slabs reach overhang past the gable walls along the ridge too.
        double a0 = alongX ? y0 : x0, a1 = alongX ? y1 : x1, b0 = alongX ? x0 : y0, b1 = alongX ? x1 : y1;
        double middle = (a0 + a1) / 2, ridge = z + (middle - a0) * pitch;
        char axis = alongX ? 'x' : 'y';
        LevelBuilder.TextureChooser gableFaces = n => Math.Abs(n.Z) < 0.01 ? gable : NoDraw;
        house.Add(LevelBuilder.Prism(axis, new double[] { a0, z, middle, ridge, a1, z }, b0, b1, gableFaces));

        // The slabs: the lower edge of each runs along the slope of the gable, from the ridge out past the wall.
        double eaveA0 = a0 - overhang, eaveA1 = a1 + overhang, drop = overhang * pitch;
        LevelBuilder.TextureChooser slab = n => n.Z > 0.2 ? roof : Beams;
        house.Add(LevelBuilder.Prism(axis, new double[] { eaveA0, z - drop, middle, ridge, middle, ridge + thickness,
                                                          eaveA0, z - drop + thickness }, b0 - overhang, b1 + overhang, slab));
        house.Add(LevelBuilder.Prism(axis, new double[] { eaveA1, z - drop, middle, ridge, middle, ridge + thickness,
                                                          eaveA1, z - drop + thickness }, b0 - overhang, b1 + overhang, slab));
        // A beam along the ridge, covering the joint of the slabs.
        double r0 = alongX ? b0 - overhang : middle - 6, r1 = alongX ? b1 + overhang : middle + 6;
        double s0 = alongX ? middle - 6 : b0 - overhang, s1 = alongX ? middle + 6 : b1 + overhang;
        house.Add(LevelBuilder.Box(alongX ? r0 : r0, alongX ? s0 : s0, ridge + thickness - 4, alongX ? r1 : r1,
                                   alongX ? s1 : s1, ridge + thickness + 4, LevelBuilder.All(Beams)));
    }

    // A chimney of brick at x0, y0 (its corner), 24 x 24, from z0 up to top.
    static void AddChimney(House house, double x0, double y0, double z0, double top)
    {
        house.Add(LevelBuilder.Box(x0, y0, z0, x0 + 24, y0 + 24, top, Sides(Brick, Beams, NoDraw)));
        house.Add(LevelBuilder.Box(x0 - 2, y0 - 2, top, x0 + 26, y0 + 26, top + 6, LevelBuilder.All(Plinth)));
    }

    // The ends of the beams of a jetty: under the storey that hangs out over the front, every 32 units.
    static void AddJettyBeams(House house, double z, double jetty)
    {
        for (double x = 12; x + 8 <= house.Width; x += 32)
            house.Add(LevelBuilder.Box(x, -jetty, z - 8, x + 8, 0, z, Sides(Beams, NoDraw, Beams)));
    }

    // ---------- the templates ----------

    // A1: a log house, one storey, a thatched roof; the ends of the logs stand out at the corners.
    static void BuildA1(House house)
    {
        double w = house.Width, d = house.Depth, height = 88;
        AddPlinth(house, 0);
        AddStorey(house, 8, height, 0, Logs, false);
        foreach (double x in new double[] { -8, w - 4 })
            foreach (double y in new double[] { -8, d - 4 })
                house.Add(LevelBuilder.Box(x, y, 8, x + 12, y + 12, 8 + height, Sides(Beams, Beams, NoDraw)));
        double door = AddDoor(house, 0, DoorX(house), 8);
        AddWindows(house, 0, false, 8, door, door + DoorWidth);
        AddWindows(house, d, true, 8, 0, 0);
        AddRoof(house, 0, 0, w, d, 8 + height, true, 1.2, 16, 24, Thatch, Planks);
    }

    // A2: a cottage of rough stone, one storey, a slate roof, a chimney at one end and a little roof over the door.
    static void BuildA2(House house)
    {
        double w = house.Width, d = house.Depth, height = Storey;
        AddPlinth(house, 0);
        AddStorey(house, 8, height, 0, Rubble, false);
        double door = AddDoor(house, 0, DoorX(house), 8);
        AddWindows(house, 0, false, 8, door, door + DoorWidth);
        AddWindows(house, d, true, 8, 0, 0);
        double ridge = 8 + height + d / 2 * 0.85;
        AddRoof(house, 0, 0, w, d, 8 + height, true, 0.85, 8, 16, Slate, Rubble);
        AddChimney(house, door < w / 2 ? w - 40 : 16, d / 2 - 12, 8 + height, ridge + 40);
        // The roof over the door: a slab of slate on two brackets.
        double porch = 8 + DoorHeight;
        house.Add(LevelBuilder.Prism('x', new double[] { -40, porch + 16, 0, porch + 36, 0, porch + 44, -40, porch + 24 },
                                     door - 16, door + DoorWidth + 16, n => n.Z > 0.2 ? Slate : Beams));
        foreach (double x in new double[] { door - 12, door + DoorWidth + 4 })
            house.Add(LevelBuilder.Beam('x', -36, 8 + DoorHeight + 20, 0, 8 + DoorHeight - 16, 6, x, x + 8,
                                        LevelBuilder.All(Beams)));
    }

    // A3: a hut of daub, one low storey, thatch, and an awning of planks on two posts before the door.
    static void BuildA3(House house)
    {
        double w = house.Width, d = house.Depth, height = 80;
        AddPlinth(house, 0);
        AddStorey(house, 8, height, 0, Daub, false);
        double door = AddDoor(house, 0, DoorX(house), 8);
        AddWindows(house, 0, false, 8, door, door + DoorWidth);
        AddWindows(house, d, true, 8, 0, 0);
        AddRoof(house, 0, 0, w, d, 8 + height, true, 1.1, 16, 20, Thatch, Daub);
        double x0 = door - 24, x1 = door + DoorWidth + 24, low = 8 + 72, high = 8 + height - 4;
        house.Add(LevelBuilder.Prism('x', new double[] { -64, low, 0, high, 0, high + 4, -64, low + 4 }, x0, x1,
                                     n => n.Z > 0.2 ? Boards : Beams));
        foreach (double x in new double[] { x0 + 2, x1 - 8 })
            house.Add(LevelBuilder.Box(x, -60, 8, x + 6, -54, low + 2, LevelBuilder.All(Beams)));
    }

    // B1: half-timbering over a storey of stone; the upper storey hangs out over the street on the ends of its beams.
    static void BuildB1(House house)
    {
        double w = house.Width, d = house.Depth, jetty = 24;
        AddPlinth(house, 0);
        AddStorey(house, 8, Storey, 0, Ashlar, false);
        AddStorey(house, 8 + Storey, Storey, -jetty, HalfTimber, true);
        AddJettyBeams(house, 8 + Storey, jetty);
        double door = AddDoor(house, 0, DoorX(house), 8);
        AddWindows(house, 0, false, 8, door, door + DoorWidth);
        AddWindows(house, -jetty, false, 8 + Storey, 0, 0);
        AddWindows(house, d, true, 8, 0, 0);
        AddWindows(house, d, true, 8 + Storey, 0, 0);
        AddRoof(house, 0, -jetty, w, d, 8 + 2 * Storey, true, 1.0, 8, 20, Shingles, HalfTimber);
    }

    // B2: a stone house of two storeys, a wooden balcony before the upper door and a stair up to it along the side.
    static void BuildB2(House house)
    {
        double w = house.Width, d = house.Depth, upper = 8 + Storey;
        AddPlinth(house, 0);
        AddStorey(house, 8, 2 * Storey, 0, Ashlar, false);
        double door = AddDoor(house, 0, 24, 8);
        AddWindows(house, 0, false, 8, door, door + DoorWidth);
        AddWindows(house, d, true, 8, 0, 0);
        AddWindows(house, d, true, upper, 0, 0);

        // The balcony: a deck of boards 1.5 m deep along the right half of the front, on three beams, with a rail.
        double b0 = w / 2 - 16, b1 = w - 8;
        house.Add(LevelBuilder.Box(b0, -48, upper - 8, b1, 0, upper, Sides(Beams, Boards, Beams)));
        for (double x = b0 + 4; x < b1; x += (b1 - b0 - 16) / 2)
            house.Add(LevelBuilder.Beam('x', -44, upper - 8, 0, upper - 48, 6, x, x + 8, LevelBuilder.All(Beams)));
        for (double x = b0; x <= b1 - 6; x += (b1 - b0 - 6) / 4)
            house.Add(LevelBuilder.Box(x, -48, upper, x + 6, -42, upper + 36, LevelBuilder.All(Beams)));
        house.Add(LevelBuilder.Box(b0, -48, upper + 36, b1, -42, upper + 42, LevelBuilder.All(Beams)));
        AddPicture(house, Door, 0, false, b0 + 24, upper, DoorWidth, DoorHeight, 1);
        AddWindows(house, 0, false, upper, b0 + 16, b1);

        // The stair: up along the right wall from the front, twelve steps of 8 (12 deep), to a landing of stone before a
        // door into the upper storey.
        for (int i = 0; i < 12; i++)
            house.Add(LevelBuilder.Box(w, 16 + 12 * i, 8, w + 40, 16 + 12 * (i + 1), 8 + 8 * (i + 1),
                                       Sides(Rubble, Boards, NoDraw)));
        house.Add(LevelBuilder.Box(w, 160, 8, w + 48, 212, upper, Sides(Rubble, Boards, NoDraw)));
        AddSidePicture(house, Door, 166, upper, DoorWidth, DoorHeight, 1);
        house.Add(LevelBuilder.Box(w, 160, upper + DoorHeight, w + 4, 212, upper + DoorHeight + 8, LevelBuilder.All(Beams)));
        AddRoof(house, 0, 0, w, d, 8 + 2 * Storey, true, 0.8, 8, 16, Slate, Ashlar);
        AddChimney(house, 24, d - 56, 8 + 2 * Storey, 8 + 2 * Storey + d / 2 * 0.8 + 24);
    }

    // B3: a house with a shop below: a wide window with a counter, its shutter propped up as an awning; daub above.
    static void BuildB3(House house)
    {
        double w = house.Width, d = house.Depth, jetty = 12;
        AddPlinth(house, 0);
        AddStorey(house, 8, Storey, 0, Ashlar, false);
        AddStorey(house, 8 + Storey, Storey, -jetty, Daub, true);
        AddJettyBeams(house, 8 + Storey, jetty);
        double door = AddDoor(house, 0, w - 64, 8);

        // The shop: a dark opening (closed shutters behind) with a frame, a counter before it and the awning over it.
        double s0 = 24, s1 = door - 32, sill = 8 + 32, top = 8 + 80;
        AddPicture(house, Shutter, 0, false, s0, sill, s1 - s0, top - sill, 0.75);
        house.Add(LevelBuilder.Box(s0 - 8, -6, sill - 4, s1 + 8, 0, sill, LevelBuilder.All(Beams)));
        house.Add(LevelBuilder.Box(s0 - 8, -6, top, s1 + 8, 0, top + 6, LevelBuilder.All(Beams)));
        house.Add(LevelBuilder.Box(s0, -28, sill - 2, s1, -2, sill + 4, Sides(Beams, Boards, Beams)));
        house.Add(LevelBuilder.Box(s0 + 4, -24, 8, s0 + 10, -18, sill - 2, LevelBuilder.All(Beams)));
        house.Add(LevelBuilder.Box(s1 - 10, -24, 8, s1 - 4, -18, sill - 2, LevelBuilder.All(Beams)));
        house.Add(LevelBuilder.Prism('x', new double[] { -40, top - 4, 0, top + 8, 0, top + 12, -40, top }, s0, s1,
                                     n => n.Z > 0.2 ? Boards : Planks));
        AddWindows(house, -jetty, false, 8 + Storey, 0, 0);
        AddWindows(house, d, true, 8, 0, 0);
        AddWindows(house, d, true, 8 + Storey, 0, 0);
        AddRoof(house, 0, -jetty, w, d, 8 + 2 * Storey, true, 0.85, 8, 16, Slate, Daub);
    }

    // C1: narrow and tall, three storeys, each hanging out over the one below, the steep gable to the street.
    static void BuildC1(House house)
    {
        double w = house.Width, d = house.Depth, jetty = 16;
        AddPlinth(house, 0);
        AddStorey(house, 8, Storey, 0, Ashlar, false);
        double door = AddDoor(house, 0, DoorX(house), 8);
        AddWindows(house, 0, false, 8, door, door + DoorWidth);
        AddWindows(house, d, true, 8, 0, 0);
        for (int k = 1; k <= 2; k++)
        {
            double floor = 8 + k * Storey;
            AddStorey(house, floor, Storey, -jetty * k, HalfTimber, true);
            AddJettyBeams(house, floor, jetty * k);
            AddWindows(house, -jetty * k, false, floor, 0, 0);
            AddWindows(house, d, true, floor, 0, 0);
        }
        AddRoof(house, 0, -2 * jetty, w, d, 8 + 3 * Storey, false, 1.5, 8, 16, Shingles, HalfTimber);
        // A small window in the gable.
        AddWindow(house, -2 * jetty, false, w / 2 - WindowWidth / 2, 8 + 3 * Storey + 16);
    }

    // C2: a merchant's house of stone blocks, three storeys, a gate into the yard, slate with dormer windows, two
    // chimneys.
    static void BuildC2(House house)
    {
        double w = house.Width, d = house.Depth, top = 8 + 3 * Storey;
        AddPlinth(house, 0);
        AddStorey(house, 8, 3 * Storey, 0, Blocks, false);

        // The gate: two leaves 2.5 m wide under a lintel of stone, at the left; the way into the house is through the
        // yard.
        double g0 = 24, g1 = g0 + 80;
        AddPicture(house, Gate, 0, false, g0, 8, g1 - g0, 104, 80 / 64.0, 104 / 64.0);
        house.Add(LevelBuilder.Box(g0 - 12, -8, 8 + 104, g1 + 12, 0, 8 + 120, LevelBuilder.All(Plinth)));
        foreach (double x in new double[] { g0 - 12, g1 })
            house.Add(LevelBuilder.Box(x, -8, 8, x + 12, 0, 8 + 104, LevelBuilder.All(Plinth)));
        AddWindows(house, 0, false, 8, g0 - 16, g1 + 16);
        for (int k = 1; k <= 2; k++)
        {
            AddWindows(house, 0, false, 8 + k * Storey, 0, 0);
            AddWindows(house, d, true, 8 + k * Storey, 0, 0);
        }
        AddWindows(house, d, true, 8, 0, 0);
        // A string course of stone between the storeys.
        for (int k = 1; k <= 2; k++)
            house.Add(LevelBuilder.Box(-2, -4, 8 + k * Storey - 4, w + 2, 0, 8 + k * Storey + 2, LevelBuilder.All(Plinth)));

        double pitch = 0.9, ridge = top + d / 2 * pitch;
        AddRoof(house, 0, 0, w, d, top, true, pitch, 8, 16, Slate, Blocks);
        AddChimney(house, 16, d / 2 - 12, top, ridge + 32);
        AddChimney(house, w - 40, d / 2 - 12, top, ridge + 32);

        // Dormers: three little houses on the front slope, each a window with a gable of its own.
        for (int i = 0; i < 3; i++)
        {
            double x0 = w * (i + 1) / 4 - 28, x1 = x0 + 56, y0 = 24, z0 = top + y0 * pitch - 8, h = 56;
            house.Add(LevelBuilder.Box(x0, y0, z0, x1, y0 + 72, z0 + h, Sides(Blocks, NoDraw, NoDraw)));
            AddPicture(house, Windows[i % 3], y0, false, x0 + 12, z0 + 8 + 4, WindowWidth, WindowHeight - 8, 0.5);
            house.Add(LevelBuilder.Prism('y', new double[] { x0 - 6, z0 + h, (x0 + x1) / 2, z0 + h + 28, x1 + 6, z0 + h },
                                         y0 - 6, y0 + 72, n => n.Z > 0.2 ? Slate : Blocks));
        }
    }

    // C3: the tavern: a storey of stone, two of half-timbering hanging out over the street, shingles, and a sign on an
    // iron bracket over the door.
    static void BuildC3(House house)
    {
        double w = house.Width, d = house.Depth, jetty = 16;
        AddPlinth(house, 0);
        AddStorey(house, 8, Storey, 0, Ashlar, false);
        double door = AddDoor(house, 0, w / 2 - DoorWidth / 2, 8);
        // A double door: a second leaf beside the first.
        AddPicture(house, Door, 0, false, door + DoorWidth, 8, DoorWidth, DoorHeight, 1);
        AddWindows(house, 0, false, 8, door - 8, door + 2 * DoorWidth + 8);
        AddWindows(house, d, true, 8, 0, 0);
        for (int k = 1; k <= 2; k++)
        {
            double floor = 8 + k * Storey;
            AddStorey(house, floor, Storey, -jetty * k, HalfTimber, true);
            AddJettyBeams(house, floor, jetty * k);
            AddWindows(house, -jetty * k, false, floor, 0, 0);
            AddWindows(house, d, true, floor, 0, 0);
        }
        AddRoof(house, 0, -2 * jetty, w, d, 8 + 3 * Storey, true, 1.0, 8, 24, Shingles, HalfTimber);
        AddChimney(house, w - 48, d - 72, 8 + 3 * Storey, 8 + 3 * Storey + (d + 2 * jetty) / 2 + 32);

        // The sign: a beam out of the wall over the door, a board hanging from it on two chains.
        double x = door + DoorWidth, z = 8 + DoorHeight + 16;
        house.Add(LevelBuilder.Box(x - 3, -56, z + 4, x + 3, 0, z + 10, LevelBuilder.All(Beams)));
        house.Add(LevelBuilder.Beam('x', -24, z + 4, 0, z - 20, 4, x - 2, x + 2, LevelBuilder.All(Beams)));
        house.Add(LevelBuilder.Box(x - 2, -52, z - 30, x + 2, -16, z - 6, LevelBuilder.All(Boards)));
        foreach (double y in new double[] { -48, -22 })
            house.Add(LevelBuilder.Box(x - 1, y, z - 6, x + 1, y + 2, z + 4, LevelBuilder.All("Episode1/Metal_RustyIron")));
    }

    // ---------- the preview ----------

    // A map of its own with buildings on a floor of mud, three to a row, each turned a little, for the preview page
    // (Tools/LevelBuilder/Preview.ps1). Not part of the game. set is "houses" (the nine houses, a row for A, B and C) or
    // "outbuildings" (see Outbuildings.cs). Returns the labels of the page: for every building its template and the
    // point over it, as a JavaScript array.
    public static string RunPreview(string mapPath, string set)
    {
        string[] templates = set == "outbuildings" ? Outbuildings : Templates;
        string labels = "[";
        Directory.CreateDirectory(Path.GetDirectoryName(mapPath));
        File.WriteAllText(mapPath, "// Game: Abomination\r\n// Format: Valve\r\n// entity 0\r\n{\r\n" +
                                   "\"mapversion\" \"220\"\r\n" +
                                   "\"classname\" \"worldspawn\"\r\n}\r\n");
        List<LevelBuilder.Brush> brushes = new List<LevelBuilder.Brush>();
        brushes.Add(LevelBuilder.Box(-1024, -2560, -32, 1024, 640, 0, LevelBuilder.All("Episode1/Floor_Mud")));
        for (int i = 0; i < templates.Length; i++)
        {
            int row = i / 3, column = i % 3;
            double x = (column - 1) * 560, y = 320 - row * 900, angle = (column - 1) * 6;
            // What stands in the water is lifted, so its part under the water shows: the stilts, the wheel, the arches.
            double z = templates[i] == "Boathouse" ? 192 : templates[i] == "Bridge" ? 320 : templates[i] == "Mill" ? 80 : 0;
            if (templates[i] == "Bridge") y -= 640;
            brushes.AddRange(Build(templates[i], x, y, z, angle, 7 + i));
            double labelY = y + Size(templates[i])[1] / 2, labelZ = 8 + Storey * (row + 1) + 200;
            labels += "['" + templates[i] + "', " + x + ", " + labelY + ", " + labelZ + "],";
        }
        LevelBuilder.WriteLayer(mapPath, "Houses", brushes, null, null, null);
        Console.WriteLine("Houses: " + brushes.Count + " brushes in the preview");
        return labels + "]";
    }
}
