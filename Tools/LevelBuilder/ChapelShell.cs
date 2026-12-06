using System;
using System.Collections.Generic;

// The shell of the chapel of Chapel.map (see Build/Plans/Chapel.png and ChapelExpansion.html): the nave and the apse,
// walls with pointed openings for the doors, the windows, the arch into the apse and the passage to the crypt, the floor
// on its foundation, a plinth, buttresses, gables, gabled roofs of shingles with their wooden trusses, iron grates in the
// windows, the doors standing open, and the stair house of the crypt against the east wall (AddCryptStair). What
// stands inside is built by ChapelInterior.cs.
//
// The nave inside is x 0..768, y 0..1280 (24 x 40 m), the walls 32 thick around it and 320 high; the main door is in the
// south wall (y < 0), a side door in the east wall leads to the graveyard. North of the nave, through a wide arch, the
// apse: x 192..576, 8 m deep, as high as the nave, with a roof of its own.
public static class ChapelShell
{
    const string Blocks = "Episode1/Wall_MossyBlocks";
    // The outside: walls of sandstone ashlar, weathered (rain streaks and moss) up to OutsideWeatheredTop, on a
    // plinth of dark stone; stained glass (a corpse on a slab) in the two windows of the front.
    const string Sandstone = "Episode1/Wall_SandstoneAshlar";
    const string Weathered = "Episode1/Wall_WeatheredAshlar";
    const string DarkPlinth = "Episode1/Stone_DarkPlinth";
    const string CorpseGlass = "Episode1/Window_CorpseGlass";
    public const double OutsideWeatheredTop = 96;
    const string IronBand = "Episode1/Trim_IronBand";
    const string Planks = "Episode1/Wall_RottenPlanks";
    const string Shingles = "Episode1/Roof_Shingles";
    const string Flagstone = "Episode1/Floor_MossyFlagstone";
    const string WetFlagstone = "Episode1/Floor_WetFlagstone";
    const string TowerDoorPicture = "Episode1/Door_Chapel";

    // The nave inside, the thickness of the walls, their height, the ground outside.
    const double Width = 768, Length = 1280, Wall = 32, Height = 320, Ground = -48;

    // The apse inside: from the arch in the north wall of the nave (y Length) to its own north wall.
    const double ApseLeft = 192, ApseRight = 576, ApseNorth = Length + 256;

    // The main door in the south wall (x MainDoorLeft..MainDoorRight, 4 m) and the side door in the east wall (y along
    // it, 3 m), and the opening into the stair of the crypt in the east wall (see AddCryptStair). Both doors have a
    // low, flat arch: straight sides up to the springing, then three steps of 8, each closing a quarter of the half width
    // more. The main door ends at 112 under the choir loft (88 + 3 * 8); its steps close 16, 32 and 48 on each side, so
    // its arch rises 24 over 128: a gentle curve instead of a tall point.
    const double MainDoorLeft = 320, MainDoorRight = 448, MainDoorSpringing = 88;
    const double SideDoorSouth = 880, SideDoorNorth = 976, SideDoorSpringing = 104, CryptSouth = 640, CryptNorth = 768;
    const double FlatArchStep = 8;

    // The two windows of the front, above the choir loft on both sides of the main door: 96 wide (x FrontWindowLefts..
    // +96), from FrontWindowBottom straight up 48 and three steps of 16 to the top (FrontWindowBottom + 96), as high as
    // wide, so the square picture of the stained glass fits them without stretching.
    static readonly double[] FrontWindowLefts = { 160, 512 };
    const double FrontWindowBottom = 208;

    // The leaves of the doors: planks (Door_Planks, a seamless band of the planks of a leaf, its grain upright) with
    // straps, hinges and a ring of rusty iron made of brushes, so nothing is stretched whatever the shape of the leaf.
    const string LeafPlanks = "Episode1/Door_Planks";
    const string RustyIron = "Episode1/Metal_RustyIron";

    // One leaf of an open door, width wide, shaped as its half of the doorway: straight up to the springing, then the
    // three steps of the arch, each starting a quarter of width further from the hinge (Opening.Inset closes the doorway
    // the same way from its sides, so the two leaves closed would fill the arch without a gap). The door is swung
    // inside through 90 degrees: the leaf stands across the wall, its hinge edge at hinge (on the wall) and its free
    // edge at hinge + sign * width; a point of it is given by d, how far it is from the hinge (0..width), and z.
    //   - alongY: the leaf runs along y (the main door in the south wall) and is thin along x (thin0..thin1); otherwise it
    //     runs along x (the side door in the east wall) and is thin along y.
    //   - Example: the main door, width 64, springing 88: the leaf is 88 high for its whole width, 96 high from 16 to
    //     64 from the hinge, 104 high from 32, 112 high from 48 (the middle of the doorway, its top).
    // The planks show at 1 unit per pixel, v = -z + 0: the texture repeats every 64 up, its seam (a faint dark row) at
    // z 64 and 128, where the middle strap covers it.
    // On each wide face, standing out of it: three straps (6 high, 1 out) across the leaf at z 12, 61 and 14 below the
    // springing, a wider plate at the hinge end of each (12 long, 12 high), three rivets on each strap (2 x 2, 1 more
    // out), and a ring handle near the free edge at half the springing: eight bars round an octagon of radius 6 under
    // a little plate it hangs from.
    static void AddOpenLeaf(List<LevelBuilder.Brush> brushes, bool alongY, double thin0, double thin1, double hinge,
                            double sign, double width, double springing)
    {
        LevelBuilder.TextureChooser iron = LevelBuilder.All(RustyIron);
        for (int part = 0; part <= 3; part++)
        {
            // Part 0 is the straight leaf up to the springing; part s (1..3) is the step s of the arch above it.
            double d0 = part == 0 ? 0 : width / 4 * part, d1 = width;
            double z0 = part == 0 ? 0 : springing + (part - 1) * FlatArchStep, z1 = springing + part * FlatArchStep;
            double c0 = hinge + sign * d0, c1 = hinge + sign * d1;
            brushes.Add(alongY
                ? LevelBuilder.Box(thin0, c0, z0, thin1, c1, z1, n => Math.Abs(n.X) > 0.5 ? LeafPlanks : Planks)
                : LevelBuilder.Box(c0, thin0, z0, c1, thin1, z1, n => Math.Abs(n.Y) > 0.5 ? LeafPlanks : Planks));
        }

        // The iron on both wide faces. side -1 is the face at thin0, +1 the face at thin1; out0..out1 is how far a part
        // stands out of that face (t is the coordinate across the leaf: x for alongY, y otherwise).
        foreach (int side in new int[] { -1, +1 })
        {
            double face = side < 0 ? thin0 : thin1;
            Func<double, double, double> t0 = (out0, out1) => side < 0 ? face - out1 : face + out0;
            Func<double, double, double> t1 = (out0, out1) => side < 0 ? face - out0 : face + out1;
            Action<double, double, double, double, double, double> part = (pd0, pd1, z0, z1, out0, out1) =>
            {
                double c0 = hinge + sign * pd0, c1 = hinge + sign * pd1;
                brushes.Add(alongY ? LevelBuilder.Box(t0(out0, out1), c0, z0, t1(out0, out1), c1, z1, iron)
                                   : LevelBuilder.Box(c0, t0(out0, out1), z0, c1, t1(out0, out1), z1, iron));
            };
            foreach (double strap in new double[] { 12, 61, springing - 14 })
            {
                part(1, width - 1, strap, strap + 6, 0, 1);
                part(0, 12, strap - 3, strap + 9, 0, 1.5);
                foreach (double d in new double[] { 20, (width + 12) / 2, width - 8 })
                    part(d - 1, d + 1, strap + 2, strap + 4, 1, 2);
            }

            // The ring: its middle d ringD, z ringZ; the bars are beams in the plane of the leaf (along it and up), so
            // they are prisms pushed across it (along x for alongY, along y otherwise), from 1 to 2.5 out of the face.
            double ringD = width - 14, ringZ = springing / 2, radius = 6;
            for (int k = 0; k < 8; k++)
            {
                double a0 = Math.PI / 8 + k * Math.PI / 4, a1 = a0 + Math.PI / 4;
                brushes.Add(LevelBuilder.Beam(alongY ? 'x' : 'y',
                    hinge + sign * (ringD + radius * Math.Cos(a0)), ringZ + radius * Math.Sin(a0),
                    hinge + sign * (ringD + radius * Math.Cos(a1)), ringZ + radius * Math.Sin(a1), 1.5,
                    t0(1, 2.5), t1(1, 2.5), iron));
            }
            part(ringD - 2, ringD + 2, ringZ + radius - 1, ringZ + radius + 4, 0, 2);
        }
    }

    // The front of the chapel (the outside of the south wall), so it is more than a wall with a door:
    //   - Stained glass in the two windows of the front: a pane in the middle of the wall, shaped as the opening (a
    //     rectangle up to the springing and a narrower piece for every step, 12 more in on each side per step, as
    //     Opening.Inset closes it). Its two faces (normal along y: U along x, V down, see LevelBuilder.TextureAxes)
    //     show the picture (128 pixels) at 0.75 units per pixel (96 / 128): u = x / 0.75 + OffsetU is 0 at the left of
    //     the window, and v = -z / 0.75 + OffsetV is 0 at its top.
    //   - A portal round the main door: two jambs standing 12 out of the wall beside the doorway, on the plinth (from
    //     z 32: lower down their inner faces lay in the plane of the ends of the plinth at the doorway, and flickered),
    //     weathered up to OutsideWeatheredTop like the walls and sandstone above, and over them a gable of sandstone (a
    //     triangle 176 wide, rising from the top of the doorway, z 112, to 176).
    static void AddFront(List<LevelBuilder.Brush> brushes)
    {
        LevelBuilder.TextureChooser sandstone = LevelBuilder.All(Sandstone);
        foreach (double left in FrontWindowLefts)
            for (int part = 0; part <= 3; part++)
            {
                double inset = part == 0 ? 0 : 12 * part;
                double z0 = part == 0 ? FrontWindowBottom : FrontWindowBottom + 48 + 16 * (part - 1);
                double z1 = FrontWindowBottom + 48 + 16 * part;
                LevelBuilder.Brush pane = LevelBuilder.Box(left + inset, -18, z0, left + 96 - inset, -14, z1,
                                                           LevelBuilder.All(CorpseGlass));
                foreach (LevelBuilder.Face face in pane.Faces)
                {
                    face.ScaleU = face.ScaleV = 0.75;
                    face.OffsetU = -left / 0.75;
                    face.OffsetV = (FrontWindowBottom + 96) / 0.75;
                }
                brushes.Add(pane);
            }

        foreach (double left in new double[] { MainDoorLeft - 16, MainDoorRight })
        {
            brushes.Add(LevelBuilder.Box(left, -Wall - 12, 32, left + 16, -Wall, OutsideWeatheredTop,
                                         LevelBuilder.All(Weathered)));
            brushes.Add(LevelBuilder.Box(left, -Wall - 12, OutsideWeatheredTop, left + 16, -Wall, 112, sandstone));
        }
        brushes.Add(LevelBuilder.Prism('y', new double[] {
            MainDoorLeft - 24, 112, MainDoorRight + 24, 112, (MainDoorLeft + MainDoorRight) / 2, 176 }, -Wall - 12, -Wall,
            sandstone));
    }

    // The closed door into the bell tower in the south wall (x TowerDoorLeft..+64), where the tower stands against it.
    const double TowerDoorLeft = 16;

    // The roof: its underside rises Pitch units per unit across, from the inner top edge of the long walls (x 0 and 768,
    // z 320) to the ridge over the middle; it is Thickness thick (measured upwards) and overhangs the walls.
    const double Pitch = 0.75, RoofThickness = 20, Overhang = 48;
    const double Ridge = Height + Pitch * Width / 2;

    // A pointed opening in a wall: from along0 to along1, from bottom up to springing straight, then Steps steps of
    // StepHeight, each narrower on both sides (the pixel arch of the concept art).
    public class Opening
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

    // The texture a wall shows inside at height z: a band of iron at the floor, the mossy blocks above (the bands of
    // arches and plaster higher up, from the room drawn by hand, are gone: they cut the walls in stripes).
    static string InsideBand(double z)
    {
        return z < 32 ? IronBand : Blocks;
    }

    // A straight wall: thickness from t0 to t1 across, from a0 to a1 along, from z0 to z1. alongX: the wall runs along x
    // (south and north) or along y (west and east). insideSign: which way the room is, across the wall (+1 or -1). The wall
    // is cut into layers at every height where something changes (a band of texture, an opening, a step of an arch), and
    // every layer into the pieces between the openings. insideTexture gives the texture inside at a height; by default the
    // bands of the chapel (InsideBand). The bell tower builds its walls with it too. The ends of the wall (at a0 and a1)
    // show the outside stone, as where they are seen they are outside corners.
    public static void AddWall(List<LevelBuilder.Brush> brushes, bool alongX, double t0, double t1, double a0, double a1,
                               double z0, double z1, int insideSign, List<Opening> openings,
                               Func<double, string> insideTexture = null)
    {
        SortedSet<double> heights = new SortedSet<double> { z0, z1, 32, OutsideWeatheredTop };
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
            string band = insideTexture != null ? insideTexture(za) : InsideBand(za);
            LevelBuilder.TextureChooser texture = n =>
            {
                double across = alongX ? n.Y : n.X;
                // Inside the band of the room; outside sandstone, weathered low down; the reveals of the openings (and the
                // tops and bottoms of the pieces) the stone of the room, as they are seen from inside too.
                if (across * insideSign > 0.5) return band;
                if (across * insideSign < -0.5) return za < OutsideWeatheredTop ? Weathered : Sandstone;
                return Blocks;
            };

            // The pieces of this layer: from a0 to a1 without the openings at this height. The faces at the two ends of
            // the wall (normal along it) get the outside stone instead of the stone of the reveals.
            string outside = za < OutsideWeatheredTop ? Weathered : Sandstone;
            Func<LevelBuilder.Brush, double, LevelBuilder.Brush> end = (piece, sign) =>
            {
                foreach (LevelBuilder.Face face in piece.Faces)
                    if ((alongX ? face.Normal.X : face.Normal.Y) * sign > 0.5) face.Texture = outside;
                return piece;
            };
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
                if (gap[0] > start)
                {
                    LevelBuilder.Brush piece = Piece(alongX, t0, t1, start, gap[0], za, zb, texture);
                    brushes.Add(start == a0 ? end(piece, -1) : piece);
                }
                start = Math.Max(start, gap[1]);
            }
            if (a1 > start)
            {
                LevelBuilder.Brush piece = Piece(alongX, t0, t1, start, a1, za, zb, texture);
                brushes.Add(end(start == a0 ? end(piece, -1) : piece, +1));
            }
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

    // The stair house of the crypt, against the east wall of the nave outside (it replaces the passage drawn by hand,
    // whose door stood in its far wall at the height of the ground outside and seemed to lead into the graveyard). From
    // the opening in the east wall (y CryptSouth..CryptNorth, 4 m) the stair goes down in two flights with a turn, so the
    // door of the crypt starts 2 m below the ground and faces west, under the chapel:
    //   - the first flight, 4 m wide, east from the opening: three steps of 16 (x 800..896) down to the landing at the
    //     east wall (x 896..960, -64), 2 m deep (room to turn round, and for a dog: it keeps 0.9 m from every wall),
    //     running the whole width of the house;
    //   - the second flight, 3 m wide, south of a wall between the two (y 608..640, up to the roof), back west: two
    //     steps down from the landing (x 832..896), and the floor before the door (-112);
    //   - the door: the picture of a door (64 wide, 96 high, from -112) on a lining of stone against the foundation of
    //     the chapel (x 800..808), closed (the crypt comes later).
    // Inside y StairHouseSouth + Wall..CryptNorth, x 800..960; walls 32 thick from the bottom (-160) up to 176, outside
    // the ashlar of the chapel; a gabled roof of shingles over them, its ridge along x (over y 640, z 256: about half
    // as steep as the roof of the chapel, and below its eaves). The ground round it is cut out (see Courtyard.cs), so
    // it does not run through the pit. Ramps of clip over both flights, as on the stairs inside.
    const double StairHouseSouth = 480, StairHouseEast = 992, StairBottom = -160, StairHouseTop = 176;
    static void AddCryptStair(List<LevelBuilder.Brush> brushes)
    {
        double inside = Width + Wall, east = StairHouseEast - Wall, south = StairHouseSouth + Wall, wall = CryptSouth - Wall;
        Func<double, string> stone = z => Blocks;
        LevelBuilder.TextureChooser blocks = LevelBuilder.All(Blocks), clip = LevelBuilder.All("Common/Clip");
        LevelBuilder.TextureChooser step = n => n.Z > 0.5 ? WetFlagstone : Blocks;

        AddWall(brushes, true, StairHouseSouth, south, inside, StairHouseEast, StairBottom, StairHouseTop, +1,
                new List<Opening>(), stone);
        AddWall(brushes, true, CryptNorth, CryptNorth + Wall, inside, StairHouseEast, StairBottom, StairHouseTop, -1,
                new List<Opening>(), stone);
        AddWall(brushes, false, east, StairHouseEast, south, CryptNorth, StairBottom, StairHouseTop, -1,
                new List<Opening>(), stone);
        brushes.Add(LevelBuilder.Prism('x', new double[] {
            StairHouseSouth - 8, StairHouseTop, CryptNorth + Wall + 8, StairHouseTop, CryptSouth, 256 }, inside,
            StairHouseEast + 8, n => n.Z > 0.1 ? Shingles : n.Z < -0.5 ? Blocks : Sandstone));

        // The first flight and the landing.
        double landing = east - 64, doorFloor = -112, doorTop = doorFloor + 96;
        for (int k = 0; k < 3; k++)
            brushes.Add(LevelBuilder.Box(inside + 32 * k, CryptSouth, StairBottom, inside + 32 * (k + 1), CryptNorth,
                                         -16 * (k + 1), step));
        brushes.Add(LevelBuilder.Box(landing, south, StairBottom, east, CryptNorth, -64, step));
        brushes.Add(LevelBuilder.Prism('y', new double[] { landing + 32, -64, inside, 0, inside, -64 }, CryptSouth, CryptNorth,
                                       clip));

        // The wall between the flights; the lining of the foundation (and of the outside of the nave wall, seen from in
        // here) along the second flight and over the opening; the second flight, the floor before the door, the door.
        brushes.Add(LevelBuilder.Box(inside, wall, StairBottom, landing, CryptSouth, StairHouseTop, blocks));
        brushes.Add(LevelBuilder.Box(inside, south, StairBottom, inside + 8, wall, StairHouseTop, blocks));
        brushes.Add(LevelBuilder.Box(inside, CryptSouth, 160, inside + 8, CryptNorth, StairHouseTop, blocks));
        for (int k = 0; k < 2; k++)
            brushes.Add(LevelBuilder.Box(landing - 32 * (k + 1), south, StairBottom, landing - 32 * k, wall,
                                         -80 - 16 * k, step));
        brushes.Add(LevelBuilder.Box(inside + 8, south, StairBottom, inside + 32, wall, doorFloor, step));
        brushes.Add(LevelBuilder.Prism('y', new double[] { landing, doorFloor, landing, -64, inside, doorFloor }, south, wall,
                                       clip));
        double doorMiddle = (south + wall) / 2;
        LevelBuilder.Brush door = LevelBuilder.Box(inside + 8, doorMiddle - 32, doorFloor, inside + 10, doorMiddle + 32,
                                                   doorTop, n => n.X > 0.5 ? TowerDoorPicture : Blocks);
        // The picture on its face towards the stair (normal +x: U along y, V down): 64 pixels across 64 units, and
        // down 96 units (1.5 a pixel): u = y + OffsetU is 0 at its south edge, v = -z / 1.5 + OffsetV is 0 at its top.
        foreach (LevelBuilder.Face face in door.Faces)
            if (face.Normal.X > 0.5)
            {
                face.ScaleV = 1.5;
                face.OffsetU = -(doorMiddle - 32);
                face.OffsetV = doorTop / 1.5;
            }
        brushes.Add(door);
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
        LevelBuilder.TextureChooser sandstone = LevelBuilder.All(Sandstone), planks = LevelBuilder.All(Planks);
        LevelBuilder.TextureChooser plinth = LevelBuilder.All(DarkPlinth);
        LevelBuilder.TextureChooser floor = n => n.Z > 0.5 ? Flagstone : DarkPlinth;

        // The walls of the nave. The south and north walls run the whole width with the corners; the west and east ones
        // fit between them. Windows stand between the pillars (y 288, 544, 800, 1056): five in the west wall, high above
        // the balcony; three in the east wall, which also has the passage to the crypt and the side door. The north wall
        // opens into the apse with a wide pointed arch. The main door is no higher than the bottom of the choir loft over
        // it (z 112, see ChapelInterior.cs), and the first window of the east wall starts above the loft. West of the main
        // door, in the corner under the loft, the door into the bell tower (see BellTower.cs). Above the loft, on both sides
        // of the main door, the two windows of the front with stained glass (see AddFront).
        AddWall(brushes, true, -Wall, 0, -Wall, Width + Wall, 0, Height, +1, new List<Opening> {
            new Opening { Along0 = MainDoorLeft, Along1 = MainDoorRight, Bottom = 0, Springing = MainDoorSpringing,
                          StepHeight = FlatArchStep, HasGrate = false },
            new Opening { Along0 = FrontWindowLefts[0], Along1 = FrontWindowLefts[0] + 96, Bottom = FrontWindowBottom,
                          Springing = FrontWindowBottom + 48, HasGrate = false },
            new Opening { Along0 = FrontWindowLefts[1], Along1 = FrontWindowLefts[1] + 96, Bottom = FrontWindowBottom,
                          Springing = FrontWindowBottom + 48, HasGrate = false },
            new Opening { Along0 = TowerDoorLeft, Along1 = TowerDoorLeft + 64, Bottom = 0, Springing = 64,
                          HasGrate = false } });
        AddWall(brushes, true, Length, Length + Wall, -Wall, Width + Wall, 0, Height, -1, new List<Opening> {
            new Opening { Along0 = ApseLeft, Along1 = ApseRight, Bottom = 0, Springing = 224, StepHeight = 24,
                          HasGrate = false } });
        AddWall(brushes, false, -Wall, 0, 0, Length, 0, Height, +1, new List<Opening> {
            Window(112, 176), Window(368, 176), Window(624, 176), Window(880, 176), Window(1136, 176) });
        AddWall(brushes, false, Width, Width + Wall, 0, Length, 0, Height, -1, new List<Opening> {
            Window(112, 176), Window(368, 112), Window(1136, 112),
            new Opening { Along0 = CryptSouth, Along1 = CryptNorth, Bottom = 0, Springing = 160, Steps = 0, HasGrate = false },
            new Opening { Along0 = SideDoorSouth, Along1 = SideDoorNorth, Bottom = 0, Springing = SideDoorSpringing,
                          StepHeight = FlatArchStep, HasGrate = false } });

        // The walls of the apse: its west and east walls fit between the nave and its north wall. A window in each.
        AddWall(brushes, false, ApseLeft - Wall, ApseLeft, Length + Wall, ApseNorth, 0, Height, +1,
                new List<Opening> { Window(Length + 96, 112) });
        AddWall(brushes, false, ApseRight, ApseRight + Wall, Length + Wall, ApseNorth, 0, Height, -1,
                new List<Opening> { Window(Length + 96, 112) });
        AddWall(brushes, true, ApseNorth, ApseNorth + Wall, ApseLeft - Wall, ApseRight + Wall, 0, Height, -1,
                new List<Opening> { Window(336, 112) });

        // The doors stand open: two leaves each, half as wide as the doorway, swung inside through 90 degrees, so each
        // stands across the wall it closed, its hinge on the side of the doorway (see AddOpenLeaf).
        double mainLeaf = (MainDoorRight - MainDoorLeft) / 2, sideLeaf = (SideDoorNorth - SideDoorSouth) / 2;
        AddOpenLeaf(brushes, true, MainDoorLeft - 8, MainDoorLeft, 0, +1, mainLeaf, MainDoorSpringing);
        AddOpenLeaf(brushes, true, MainDoorRight, MainDoorRight + 8, 0, +1, mainLeaf, MainDoorSpringing);
        AddOpenLeaf(brushes, false, SideDoorSouth - 8, SideDoorSouth, Width, -1, sideLeaf, SideDoorSpringing);
        AddOpenLeaf(brushes, false, SideDoorNorth, SideDoorNorth + 8, Width, -1, sideLeaf, SideDoorSpringing);
        AddFront(brushes);
        AddCryptStair(brushes);

        // The door into the bell tower is closed: planks set into the opening a little behind the face of the wall, a
        // rectangle up to the springing and a narrower one for every step of the arch (as Opening.Inset closes it: 8 more
        // on each side per step of 16). The face to the nave shows the picture of a door (64 x 128 pixels), shifted so its
        // left edge is at the left side of the opening (u = x - TowerDoorLeft) and its top at the top of the arch
        // (v = 112 - z), so the arch of the picture fits the arch of the opening.
        for (int step = 0; step <= 3; step++)
        {
            double inset = 8 * step, z0 = step == 0 ? 0 : 48 + 16 * step, z1 = 64 + 16 * step;
            LevelBuilder.Brush door = LevelBuilder.Box(TowerDoorLeft + inset, -12, z0, TowerDoorLeft + 64 - inset, -4, z1,
                                                       n => n.Y > 0.5 ? TowerDoorPicture : Planks);
            foreach (LevelBuilder.Face face in door.Faces)
                if (face.Normal.Y > 0.5) { face.OffsetU = -TowerDoorLeft; face.OffsetV = 112; }
            brushes.Add(door);
        }

        // The foundation under the walls, up to the floor (z 0, flagstones on top), from the ground outside; under the
        // apse too.
        brushes.Add(LevelBuilder.Box(-Wall, -Wall, Ground, Width + Wall, Length + Wall, 0, floor));
        brushes.Add(LevelBuilder.Box(ApseLeft - Wall, Length + Wall, Ground, ApseRight + Wall, ApseNorth + Wall, 0, floor));

        // Two steps down from the side door to the ground of the graveyard, with a ramp of clip over them (see
        // World::IsClipBrush), as at the main door.
        double stepsSouth = SideDoorSouth - 16, stepsNorth = SideDoorNorth + 16;
        brushes.Add(LevelBuilder.Box(Width + Wall, stepsSouth, Ground, Width + Wall + 32, stepsNorth, -16, floor));
        brushes.Add(LevelBuilder.Box(Width + Wall + 32, stepsSouth, Ground, Width + Wall + 64, stepsNorth, -32, floor));
        brushes.Add(LevelBuilder.Prism('y', new double[] { Width + Wall + 64, Ground, Width + Wall, 0, Width + Wall, Ground },
                                       stepsSouth, stepsNorth, LevelBuilder.All("Common/Clip")));

        // The plinth: a wider base around the walls, 16 out and up to z 32 (not in the doorways, nor where the passage
        // to the crypt leaves the east wall). Nave first: south, north (on both sides of the apse), west, east.
        brushes.Add(LevelBuilder.Box(-48, -48, Ground, MainDoorLeft, -Wall, 32, plinth));
        brushes.Add(LevelBuilder.Box(MainDoorRight, -48, Ground, Width + 48, -Wall, 32, plinth));
        brushes.Add(LevelBuilder.Box(-48, Length + Wall, Ground, ApseLeft - Wall, Length + 48, 32, plinth));
        brushes.Add(LevelBuilder.Box(ApseRight + Wall, Length + Wall, Ground, Width + 48, Length + 48, 32, plinth));
        brushes.Add(LevelBuilder.Box(-48, -Wall, Ground, -Wall, Length + Wall, 32, plinth));
        brushes.Add(LevelBuilder.Box(Width + Wall, -Wall, Ground, Width + 48, StairHouseSouth - 16, 32, plinth));
        brushes.Add(LevelBuilder.Box(Width + Wall, CryptNorth + Wall + 16, Ground, Width + 48, stepsSouth, 32, plinth));
        // Round the stair house of the crypt: south, east, north.
        double houseNorth = CryptNorth + Wall;
        brushes.Add(LevelBuilder.Box(Width + Wall, StairHouseSouth - 16, Ground, StairHouseEast + 16, StairHouseSouth, 32,
                                     plinth));
        brushes.Add(LevelBuilder.Box(StairHouseEast, StairHouseSouth, Ground, StairHouseEast + 16, houseNorth, 32, plinth));
        brushes.Add(LevelBuilder.Box(Width + Wall, houseNorth, Ground, StairHouseEast + 16, houseNorth + 16, 32, plinth));
        brushes.Add(LevelBuilder.Box(Width + Wall, stepsNorth, Ground, Width + 48, Length + Wall, 32, plinth));
        // The apse: west, east, north.
        brushes.Add(LevelBuilder.Box(ApseLeft - 48, Length + 48, Ground, ApseLeft - Wall, ApseNorth + Wall, 32, plinth));
        brushes.Add(LevelBuilder.Box(ApseRight + Wall, Length + 48, Ground, ApseRight + 48, ApseNorth + Wall, 32, plinth));
        brushes.Add(LevelBuilder.Box(ApseLeft - 48, ApseNorth + Wall, Ground, ApseRight + 48, ApseNorth + 48, 32, plinth));

        // Buttresses: stone piers against the long walls of the nave between the windows, in line with the pillars, their
        // tops sloping down away from the wall; weathered up to OutsideWeatheredTop like the walls. The east wall has none
        // where the stair house of the crypt stands.
        LevelBuilder.TextureChooser weathered = LevelBuilder.All(Weathered);
        foreach (double y in new double[] { 256, 512, 768, 1024 })
        {
            brushes.Add(LevelBuilder.Box(-96, y, Ground, -Wall, y + 64, OutsideWeatheredTop, weathered));
            brushes.Add(LevelBuilder.Box(-96, y, OutsideWeatheredTop, -Wall, y + 64, 256, sandstone));
            brushes.Add(LevelBuilder.Prism('y', new double[] { -96, 256, -Wall, 256, -Wall, 288 }, y, y + 64, sandstone));
        }
        foreach (double y in new double[] { 256, 1024 })
        {
            brushes.Add(LevelBuilder.Box(Width + Wall, y, Ground, Width + 96, y + 64, OutsideWeatheredTop, weathered));
            brushes.Add(LevelBuilder.Box(Width + Wall, y, OutsideWeatheredTop, Width + 96, y + 64, 256, sandstone));
            brushes.Add(LevelBuilder.Prism('y', new double[] { Width + 96, 256, Width + Wall, 256, Width + Wall, 288 },
                                           y, y + 64, sandstone));
        }

        // Gables: the triangles of the south and north walls up to the ridge, under the roof. Their sloped edges follow
        // the underside of the roof (z = 320 + Pitch * x on the west side), so the roof covers them exactly. The apse has
        // a lower gable of its own on its north wall.
        double eaveZ = Height - Pitch * Wall;
        double[] gable = { -Wall, eaveZ, Width + Wall, eaveZ, Width / 2, Ridge };
        // Their bottoms (at the eaves, z 296, inside the top of the wall) are of the blocks too: over the arch of the apse
        // (its top at 296) the bottom of the wall shows, and a bottom of another texture in its plane would flicker.
        LevelBuilder.TextureChooser southGable = n => n.Y > 0.5 || n.Z < -0.5 ? Blocks : Sandstone;
        LevelBuilder.TextureChooser northGable = n => n.Y < -0.5 || n.Z < -0.5 ? Blocks : Sandstone;
        brushes.Add(LevelBuilder.Prism('y', gable, -Wall, 0, southGable));
        brushes.Add(LevelBuilder.Prism('y', gable, Length, Length + Wall, northGable));
        double apseMiddle = (ApseLeft + ApseRight) / 2, apseRidge = Height + Pitch * (ApseRight - ApseLeft) / 2;
        brushes.Add(LevelBuilder.Prism('y', new double[] {
            ApseLeft - Wall, eaveZ, ApseRight + Wall, eaveZ, apseMiddle, apseRidge }, ApseNorth, ApseNorth + Wall, northGable));

        // The roofs: two slopes from the eaves to the ridge, shingles outside, planks inside, overhanging every wall. The
        // roof of the apse starts at the north gable of the nave, under the overhang of the roof of the nave.
        LevelBuilder.TextureChooser roof = n => n.Z > 0.3 ? Shingles : Planks;
        double eaveX = -Wall - Overhang, eaveUnderside = Height + Pitch * eaveX;
        brushes.Add(LevelBuilder.Prism('y', new double[] {
            eaveX, eaveUnderside, Width / 2, Ridge, Width / 2, Ridge + RoofThickness, eaveX, eaveUnderside + RoofThickness },
            -Wall - Overhang, Length + Wall + Overhang, roof));
        brushes.Add(LevelBuilder.Prism('y', new double[] {
            Width - eaveX, eaveUnderside, Width / 2, Ridge, Width / 2, Ridge + RoofThickness, Width - eaveX,
            eaveUnderside + RoofThickness }, -Wall - Overhang, Length + Wall + Overhang, roof));
        double apseEaveX = ApseLeft + eaveX, apseRoofSouth = Length + Wall, apseRoofNorth = ApseNorth + Wall + Overhang;
        brushes.Add(LevelBuilder.Prism('y', new double[] {
            apseEaveX, eaveUnderside, apseMiddle, apseRidge, apseMiddle, apseRidge + RoofThickness, apseEaveX,
            eaveUnderside + RoofThickness }, apseRoofSouth, apseRoofNorth, roof));
        brushes.Add(LevelBuilder.Prism('y', new double[] {
            ApseRight - eaveX, eaveUnderside, apseMiddle, apseRidge, apseMiddle, apseRidge + RoofThickness, ApseRight - eaveX,
            eaveUnderside + RoofThickness }, apseRoofSouth, apseRoofNorth, roof));

        // Trusses of wood, one over each pair of pillars and one near each end: a tie beam lying on the walls, a king post
        // up to the ridge, two struts from the foot of the post up to the purlins.
        foreach (double y in new double[] { 96, 288, 544, 800, 1056, 1184 })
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

        // The apse is short: one truss of a tie beam and a king post in its middle, and its ridge beam.
        double apseTruss = (Length + Wall + ApseNorth) / 2;
        brushes.Add(LevelBuilder.Box(ApseLeft - 16, apseTruss - 12, Height, ApseRight + 16, apseTruss + 12, Height + 24,
                                     planks));
        brushes.Add(LevelBuilder.Box(apseMiddle - 12, apseTruss - 12, Height + 24, apseMiddle + 12, apseTruss + 12, apseRidge,
                                     planks));
        brushes.Add(LevelBuilder.Box(apseMiddle - 12, Length + Wall, apseRidge - 24, apseMiddle + 12, ApseNorth, apseRidge,
                                     planks));

        return brushes;
    }

    // Which brushes of the world drawn by hand the shell replaces: the old walls (lying within one of the four wall slabs
    // of the old, shorter room, up to the old top), the pictures of the door and the windows on them, the sky that was the
    // ceiling, the old floor (one slab of flagstones under the whole old room, now the top of the foundation), and the
    // old passage to the crypt out of the east wall (x 800..992, y 608..800; see AddCryptStair).
    public static bool IsReplaced(double minX, double maxX, double minY, double maxY, double minZ, double maxZ,
                                  HashSet<string> textures)
    {
        if (textures.Contains("Common/Sky") && minZ >= 319) return true;
        if (textures.Contains(Flagstone) && minZ >= -17 && maxZ <= 1 && minX <= -32 && maxX >= 800) return true;
        if (minX >= 798 && maxX <= 994 && minY >= 606 && maxY <= 802 && minZ >= -82 && maxZ <= 178) return true;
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
