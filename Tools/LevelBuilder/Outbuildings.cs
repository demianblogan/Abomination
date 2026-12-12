using System;
using System.Collections.Generic;

// The buildings of the town that are not houses (see Build/Plans/LevelExpansion.html, "Другие здания"): a shed, a
// stable, a smithy, a warehouse with a crane over the water, a water mill, a boathouse on stilts and a stone bridge. They
// are templates as the houses are (Houses.cs: the same frame, the same parts, Build turns and moves them), so this is
// the rest of that class.
//
// The stable, the smithy and the boathouse are open on one side, so their insides are built too: floors, partitions,
// a ceiling of boards under the roof (without it the gable, whose faces look out, could be seen through from inside).
public static partial class Houses
{
    const string Iron = "Episode1/Metal_RustyIron", Straw = "Episode1/Floor_Straw", Embers = "Episode1/Floor_AshEmbers";
    const string Earth = "Episode1/Floor_GraveEarth", Crate = "Episode1/Crate_Rotten", Stump = "Episode1/Bark_DeadTree";
    const string Cobbles = "Episode1/Floor_Cobblestones";

    // The names of the templates, for the placing code and the preview.
    public static readonly string[] Outbuildings = { "Shed", "Stable", "Smithy", "Warehouse", "Mill", "Boathouse", "Bridge" };

    static double[] OutbuildingSize(string template)
    {
        switch (template)
        {
            case "Shed": return new double[] { 160, 128 };
            case "Stable": return new double[] { 320, 192 };
            case "Smithy": return new double[] { 256, 224 };
            case "Warehouse": return new double[] { 384, 256 };
            case "Mill": return new double[] { 256, 224 };
            case "Boathouse": return new double[] { 224, 320 };
            case "Bridge": return new double[] { 208, 896 };
            default: return null;
        }
    }

    static bool BuildOutbuilding(string template, House house)
    {
        switch (template)
        {
            case "Shed": BuildShed(house); return true;
            case "Stable": BuildStable(house); return true;
            case "Smithy": BuildSmithy(house); return true;
            case "Warehouse": BuildWarehouse(house); return true;
            case "Mill": BuildMill(house); return true;
            case "Boathouse": BuildBoathouse(house); return true;
            case "Bridge": BuildBridge(house); return true;
            default: return false;
        }
    }

    // ---------- parts ----------

    // A roof of one slope (a lean-to), high at the front (y0, zFront) and low at the back (y1, zBack), over x0..x1: a
    // wedge of wall from zBack up to the slope (its slope nodraw), and a slab of roof on it reaching overhang past every
    // edge.
    static void AddLeanTo(House house, double x0, double x1, double y0, double y1, double zFront, double zBack,
                          double thickness, double overhang, string roof, string wall)
    {
        double fall = (zFront - zBack) / (y1 - y0);
        house.Add(LevelBuilder.Prism('x', new double[] { y0, zBack, y0, zFront, y1, zBack }, x0, x1,
                                     n => Math.Abs(n.Z) < 0.01 ? wall : NoDraw));
        double front = zFront + overhang * fall, back = zBack - overhang * fall;
        house.Add(LevelBuilder.Prism('x', new double[] { y0 - overhang, front, y1 + overhang, back, y1 + overhang,
                                                         back + thickness, y0 - overhang, front + thickness },
                                     x0 - overhang, x1 + overhang, n => n.Z > 0.2 ? roof : Beams));
    }

    // A wall of a building open on some side: a box of the wall texture with nodraw top and bottom.
    static void AddWall(House house, double x0, double y0, double x1, double y1, double z0, double z1, string wall)
    {
        house.Add(LevelBuilder.Box(x0, y0, z0, x1, y1, z1, Sides(wall, NoDraw, NoDraw)));
    }

    // A ceiling of boards over the inside x0..x1, y0..y1, 4 thick under z.
    static void AddCeiling(House house, double x0, double y0, double x1, double y1, double z)
    {
        house.Add(LevelBuilder.Box(x0, y0, z - 4, x1, y1, z, Sides(Beams, NoDraw, Boards)));
    }

    // A post of dark wood, 12 x 12, from z0 to z1, its corner at (x, y).
    static void AddPost(House house, double x, double y, double z0, double z1)
    {
        house.Add(LevelBuilder.Box(x, y, z0, x + 12, y + 12, z1, LevelBuilder.All(Beams)));
    }

    // ---------- the templates ----------

    // A shed of planks behind a house: one room, a roof of one slope (high at the door), a door and nothing else.
    static void BuildShed(House house)
    {
        double w = house.Width, d = house.Depth;
        AddPlinth(house, 0);
        AddStorey(house, 8, 56, 0, Planks, false);
        AddLeanTo(house, 0, w, 0, d, 8 + 84, 8 + 56, 8, 12, Shingles, Planks);
        AddPicture(house, Door, 0, false, w / 2 - 20, 8, DoorWidth, 64, 1);
        house.Add(LevelBuilder.Box(w / 2 - 26, -4, 8 + 64, w / 2 + 26, 0, 8 + 70, LevelBuilder.All(Beams)));
    }

    // A stable: four stalls open to the yard behind half-doors, partitions of boards between them, straw on the floor,
    // a thatched roof.
    //
    //   back wall
    //   +----+----+----+----+     partitions every 80, half as high as the walls
    //   |    |    |    |    |
    //   |    |    |    |    |
    //   +-==-+-==-+-==-+-==-+     front: posts, a beam over the openings, a half-door (==) in each
    static void BuildStable(House house)
    {
        double w = house.Width, d = house.Depth, top = 8 + 88;
        AddPlinth(house, 0);
        AddWall(house, 0, d - 12, w, d, 8, top, Planks);
        AddWall(house, 0, 0, 12, d - 12, 8, top, Planks);
        AddWall(house, w - 12, 0, w, d - 12, 8, top, Planks);
        house.Add(LevelBuilder.Box(12, 12, 8, w - 12, d - 12, 10, Sides(Straw, Straw, NoDraw)));
        int stalls = 4;
        double stall = (w - 24) / stalls;
        for (int i = 0; i <= stalls; i++)
        {
            double x = 12 + i * stall;
            if (i > 0 && i < stalls)
            {
                AddPost(house, x - 6, 0, 8, top);
                house.Add(LevelBuilder.Box(x - 3, 12, 8, x + 3, d - 12, 8 + 56, Sides(Boards, Beams, NoDraw)));
            }
            if (i < stalls)
            {
                // The half-door: the lower half of the opening, of planks; the upper half open.
                double x0 = x + (i > 0 ? 6 : 0), x1 = x + stall - (i < stalls - 1 ? 6 : 0);
                AddPicture(house, Door, 4, false, x0, 8, x1 - x0, 44, 1);
                house.Add(LevelBuilder.Box(x0, 2, 8 + 44, x1, 6, 8 + 48, LevelBuilder.All(Beams)));
            }
        }
        house.Add(LevelBuilder.Box(0, 0, top - 16, w, 12, top, LevelBuilder.All(Beams)));
        AddCeiling(house, 12, 12, w - 12, d - 12, top);
        AddRoof(house, 0, 0, w, d, top, true, 1.0, 16, 24, Thatch, Planks);
    }

    // The smithy on the corner of the square: stone, its front half open; inside the forge of brick with glowing coals,
    // its hood and chimney going up through the roof, an anvil on a stump and a trough of water.
    static void BuildSmithy(House house)
    {
        double w = house.Width, d = house.Depth, top = 8 + 104, closed = 112;
        AddPlinth(house, 0);
        AddWall(house, 0, d - 16, w, d, 8, top, Rubble);
        AddWall(house, 0, 0, 16, d - 16, 8, top, Rubble);
        AddWall(house, w - 16, 0, w, d - 16, 8, top, Rubble);
        AddWall(house, 16, 0, closed, 16, 8, top, Rubble);
        AddWindow(house, 0, false, (16 + closed) / 2 - WindowWidth / 2, 8 + SillHeight);
        // The open front: a post in its middle and a beam over it.
        AddPost(house, (closed + w - 16) / 2 - 6, 2, 8, top - 16);
        house.Add(LevelBuilder.Box(closed, 0, top - 16, w - 16, 16, top, LevelBuilder.All(Beams)));
        house.Add(LevelBuilder.Box(16, 16, 8, w - 16, d - 16, 10, Sides(Earth, Earth, NoDraw)));

        // The forge against the back wall, on the right: a hearth of brick 1 m high, the coals on top, a hood over it
        // narrowing into the chimney.
        double f0 = w - 128, f1 = w - 24, g0 = d - 104;
        house.Add(LevelBuilder.Box(f0, g0, 10, f1, d - 16, 8 + 32, Sides(Brick, Brick, NoDraw)));
        house.Add(LevelBuilder.Box(f0 + 12, g0 + 12, 8 + 32, f1 - 12, d - 28, 8 + 36, Sides(Brick, Embers, NoDraw)));
        house.Add(LevelBuilder.Frustum(new double[] { f0, g0, f1, g0, f1, d - 16, f0, d - 16 }, 8 + 72, top, 0.6, 0,
                                       (d - 16 - g0) * 0.2, LevelBuilder.All(Brick)));
        double ridge = top + d / 2 * 0.85;
        AddChimney(house, (f0 + f1) / 2 - 12, d - 72, top - 8, ridge + 40);

        // The anvil on a stump, and the trough.
        double ax = w / 2 + 16, ay = d / 2;
        house.Add(LevelBuilder.Box(ax - 12, ay - 12, 10, ax + 12, ay + 12, 8 + 24, Sides(Stump, Stump, NoDraw)));
        house.Add(LevelBuilder.Box(ax - 6, ay - 18, 8 + 24, ax + 6, ay + 18, 8 + 30, LevelBuilder.All(Iron)));
        house.Add(LevelBuilder.Box(ax - 10, ay - 22, 8 + 30, ax + 10, ay + 22, 8 + 38, LevelBuilder.All(Iron)));
        house.Add(LevelBuilder.Box(f0 - 72, d - 48, 10, f0 - 8, d - 20, 8 + 22, Sides(Boards, Boards, NoDraw)));

        AddCeiling(house, 16, 16, w - 16, d - 16, top);
        AddRoof(house, 0, 0, w, d, top, true, 0.85, 8, 16, Slate, Rubble);
    }

    // A warehouse at the landing: a storey of stone open in front as a deep bay (a cart can be backed in), sacks and
    // crates stacked inside; a storey of planks over it with a loading door under a hoist beam; a cart before the bay.
    //
    //   +---------------------------+   back wall
    //   |  [crates]        (sacks)  |
    //   |                           |   the bay: 5 m wide, the whole depth, its floor of planks
    //   +--------+         +--------+
    //   | door   |  cart   |        |   front: wall on both sides of the bay, a beam over it
    static void BuildWarehouse(House house)
    {
        double w = house.Width, d = house.Depth, lower = 112, upper = 96, floor = 8 + lower;
        double bay0 = w / 2 - 80, bay1 = w / 2 + 80;
        AddPlinth(house, 0);
        AddWall(house, 0, d - 16, w, d, 8, floor, Ashlar);
        AddWall(house, 0, 0, bay0, d - 16, 8, floor, Ashlar);
        AddWall(house, bay1, 0, w, d - 16, 8, floor, Ashlar);
        house.Add(LevelBuilder.Box(bay0, 0, floor - 16, bay1, 16, floor, LevelBuilder.All(Beams)));
        house.Add(LevelBuilder.Box(bay0, 0, 8, bay1, d - 16, 10, Sides(Beams, "Episode1/Floor_RottenPlanks", NoDraw)));
        AddStorey(house, floor, upper, 0, Planks, true);
        AddDoor(house, 0, 32, 8);
        AddWindow(house, 0, false, w - 72, 8 + SillHeight);

        // Inside the bay: crates against the back on the left, two stacked; sacks on the right, lying in a heap.
        double back = d - 16;
        house.Add(LevelBuilder.Box(bay0 + 8, back - 40, 10, bay0 + 48, back, 10 + 40, LevelBuilder.All(Crate)));
        house.Add(LevelBuilder.Box(bay0 + 52, back - 36, 10, bay0 + 88, back, 10 + 36, LevelBuilder.All(Crate)));
        house.Add(LevelBuilder.Box(bay0 + 12, back - 36, 50, bay0 + 44, back - 4, 50 + 32, LevelBuilder.All(Crate)));
        house.Add(LevelBuilder.Box(bay0 + 16, back - 120, 10, bay0 + 48, back - 88, 10 + 32, LevelBuilder.All(Crate)));
        double[][] sacks = { new double[] { bay1 - 40, back - 24, 10 }, new double[] { bay1 - 72, back - 20, 10 },
                             new double[] { bay1 - 28, back - 56, 10 }, new double[] { bay1 - 56, back - 22, 26 },
                             new double[] { bay1 - 36, back - 90, 10 } };
        foreach (double[] s in sacks) AddSack(house, s[0], s[1], s[2], 0);

        // The loading door above the bay, the hoist beam over it and its rope with a sack.
        AddPicture(house, Door, 0, false, w / 2 - 24, floor + 8, 48, 72, 1);
        house.Add(LevelBuilder.Box(w / 2 - 6, -64, floor + 84, w / 2 + 6, 0, floor + 96, LevelBuilder.All(Beams)));
        house.Add(LevelBuilder.Box(w / 2 - 1, -53, floor + 20, w / 2 + 1, -51, floor + 84, LevelBuilder.All(Iron)));
        AddSack(house, w / 2, -52, floor - 4, 90);
        for (double x = 48; x < w - 48; x += 96)
            if (Math.Abs(x + 16 - w / 2) > 64)
                AddPicture(house, Shutter, 0, false, x, floor + SillHeight, WindowWidth, WindowHeight, 0.5);
        AddRoof(house, 0, 0, w, d, floor + upper, true, 0.9, 8, 20, Shingles, Planks);

        // The cart before the bay, its shafts down on the ground.
        AddCart(house, w / 2 - 24, -120);
    }

    // A sack of grain: a squat block of sackcloth narrowing to the top, 24 x 32 x 16 lying (angle 0) or standing (90),
    // its corner-middle at (x, y), its bottom at z.
    static void AddSack(House house, double x, double y, double z, double angle)
    {
        bool standing = angle > 45;
        double a = standing ? 11 : 16, b = standing ? 11 : 12, h = standing ? 30 : 16;
        house.Add(LevelBuilder.Frustum(new double[] { x - a, y - b, x + a, y - b, x + a, y + b, x - a, y + b }, z, z + h, 0.7,
                                       0, 0, LevelBuilder.All("Episode1/Cloth_Sackcloth")));
    }

    // A cart of boards on two wheels: its bed 1.5 x 2.5 m with low sides, the wheels (octagons, 1.2 m across) on the
    // sides of its middle, the shafts reaching forward (-y) and down to the ground. (x, y) is the left back corner of the
    // bed, which stands 0.9 m over the ground.
    static void AddCart(House house, double x, double y)
    {
        double bed = 8 + 28, width = 48, length = 80;
        house.Add(LevelBuilder.Box(x, y, bed, x + width, y + length, bed + 4, Sides(Beams, Boards, Beams)));
        foreach (double side in new double[] { x, x + width - 3 })
            house.Add(LevelBuilder.Box(side, y, bed + 4, side + 3, y + length, bed + 14, LevelBuilder.All(Boards)));
        house.Add(LevelBuilder.Box(x, y + length - 3, bed + 4, x + width, y + length, bed + 14, LevelBuilder.All(Boards)));
        double cy = y + length / 2, cz = 8 + 20, r = 20;
        double[] octagon = new double[16];
        for (int i = 0; i < 8; i++)
        {
            octagon[i * 2] = cy + r * Math.Cos((i + 0.5) * Math.PI / 4);
            octagon[i * 2 + 1] = cz + r * Math.Sin((i + 0.5) * Math.PI / 4);
        }
        house.Add(LevelBuilder.Prism('x', octagon, x - 8, x - 3, LevelBuilder.All(Beams)));
        house.Add(LevelBuilder.Prism('x', octagon, x + width + 3, x + width + 8, LevelBuilder.All(Beams)));
        house.Add(LevelBuilder.Box(x - 8, cy - 2, cz - 2, x + width + 8, cy + 2, cz + 2, LevelBuilder.All(Beams)));
        foreach (double side in new double[] { x + 4, x + width - 8 })
            house.Add(LevelBuilder.Beam('x', y + 8, bed, y - 72, 8 + 3, 4, side, side + 4, LevelBuilder.All(Beams)));
    }

    // A water mill on the west river, taller than a house and of its own shape:
    //   - a storey of rough stone and two of boards over it, a steep roof;
    //   - the lucam: a box hanging out of the front of the upper storeys under its own little gable, with the loading
    //     door and the hoist with a sack on its rope (sacks of grain go up into it, flour comes down);
    //   - a low annex of stone on the left side under a roof of one slope (the miller's room);
    //   - two old millstones leaning against the front wall;
    //   - on the right side the wheel, 7 m across, on an axle out of the wall, its lower part in the water, and the flume
    //     over its top bringing the water.
    //
    //        flume ======
    //            .-'''-.         rims: 16 straight pieces on a circle; 8 spokes; 16 paddles across both rims
    //          /    |    \
    //   wall  |-----o-----|      o the hub on the axle, which comes out of the wall
    //          \    |    /
    //            '-...-'
    static void BuildMill(House house)
    {
        double w = house.Width, d = house.Depth, stone = 112, boards = 2 * Storey, top = 8 + stone + boards;
        AddPlinth(house, 0);
        AddStorey(house, 8, stone, 0, Rubble, false);
        AddStorey(house, 8 + stone, boards, 0, Planks, true);
        double door = AddDoor(house, 0, 40, 8);
        AddWindows(house, d, true, 8, 0, 0);
        AddWindows(house, d, true, 8 + stone, 0, 0);
        AddWindows(house, d, true, 8 + stone + Storey, 0, 0);
        AddWindow(house, 0, false, 40, 8 + stone + SillHeight);
        AddWindow(house, 0, false, w - 72, 8 + stone + Storey + SillHeight);
        AddRoof(house, 0, 0, w, d, top, true, 1.2, 8, 20, Shingles, Planks);

        // The lucam: 2.5 m wide, out 1.5 m, from the first floor of boards to over the eaves, its own gable to the
        // street; the loading door on its front, the hoist beam out of its gable, the rope and a sack.
        double l0 = w / 2 + 8, l1 = l0 + 80, lz0 = 8 + stone + 16, lz1 = top + 40;
        house.Add(LevelBuilder.Box(l0, -48, lz0, l1, 0, lz1, Sides(Planks, NoDraw, Beams)));
        house.Add(LevelBuilder.Prism('y', new double[] { l0 - 8, lz1, (l0 + l1) / 2, lz1 + 48, l1 + 8, lz1 }, -56, 48,
                                     n => n.Z > 0.2 ? Shingles : Planks));
        AddPicture(house, Door, -48, false, l0 + 16, lz0 + 16, 48, 72, 1);
        // Two brackets under it, from the wall up to its front.
        foreach (double x in new double[] { l0 + 4, l1 - 12 })
            house.Add(LevelBuilder.Beam('x', 0, lz0 - 40, -44, lz0, 8, x, x + 8, LevelBuilder.All(Beams)));
        double hx = (l0 + l1) / 2;
        house.Add(LevelBuilder.Box(hx - 5, -104, lz1 + 8, hx + 5, -48, lz1 + 18, LevelBuilder.All(Beams)));
        house.Add(LevelBuilder.Box(hx - 1, -93, 8 + 64, hx + 1, -91, lz1 + 8, LevelBuilder.All(Iron)));
        AddSack(house, hx, -92, 8 + 34, 90);

        // The annex on the left: stone, a roof of one slope down to the back, a small window.
        house.Add(LevelBuilder.Box(-120, 28, -96, 0, d - 20, 8, Sides(Plinth, Plinth, NoDraw)));
        house.Add(LevelBuilder.Box(-112, 36, 8, 0, d - 28, 8 + 64, Sides(Rubble, NoDraw, NoDraw)));
        AddLeanTo(house, -112, 0, 36, d - 28, 8 + 96, 8 + 64, 8, 12, Slate, Rubble);
        AddPicture(house, Shutter, 36, false, -72, 8 + SillHeight, WindowWidth, WindowHeight - 8, 0.5);

        // The millstones against the front wall, right of the door: discs 1.3 m across, 12 thick, leaning a little.
        for (int k = 0; k < 2; k++)
        {
            double mx = door + DoorWidth + 40 + k * 52, r = 20;
            double[] disc = new double[16];
            for (int i = 0; i < 8; i++)
            {
                disc[i * 2] = mx + r * Math.Cos((i + 0.5) * Math.PI / 4);
                disc[i * 2 + 1] = 8 + r + r * Math.Sin((i + 0.5) * Math.PI / 4);
            }
            house.Add(LevelBuilder.Prism('y', disc, -14 - k * 4, -2 - k * 4,
                                         LevelBuilder.All("Episode1/Stone_LichenGranite")));
        }

        double radius = 112, cy = d / 2, cz = 8, x0 = w + 24, x1 = w + 56;
        Func<double, double, double[]> at = (angle, r) =>
            new double[] { cy + r * Math.Cos(angle), cz + r * Math.Sin(angle) };
        house.Add(LevelBuilder.Box(w, cy - 8, cz - 8, x1 + 16, cy + 8, cz + 8, LevelBuilder.All(Beams)));
        house.Add(LevelBuilder.Box(x0 + 4, cy - 16, cz - 16, x1 - 4, cy + 16, cz + 16, LevelBuilder.All(Beams)));
        for (int i = 0; i < 16; i++)
        {
            double a = i * Math.PI / 8, b = (i + 1) * Math.PI / 8;
            double[] p = at(a, radius), q = at(b, radius);
            foreach (double rim in new double[] { x0, x1 - 6 })
                house.Add(LevelBuilder.Beam('x', p[0], p[1], q[0], q[1], 8, rim, rim + 6, LevelBuilder.All(Beams)));
            double[] inner = at(a, radius - 28), outer = at(a, radius + 6);
            house.Add(LevelBuilder.Beam('x', inner[0], inner[1], outer[0], outer[1], 4, x0, x1, LevelBuilder.All(Boards)));
            if (i % 2 == 0)
            {
                double[] hub = at(a, 16), end = at(a, radius - 4);
                foreach (double rim in new double[] { x0, x1 - 6 })
                    house.Add(LevelBuilder.Beam('x', hub[0], hub[1], end[0], end[1], 6, rim, rim + 6,
                                                LevelBuilder.All(Beams)));
            }
        }
        // The flume: a trough of boards from behind the mill to over the top of the wheel, on two posts.
        double flume = cz + radius + 16;
        house.Add(LevelBuilder.Box(x0 - 4, cy - 24, flume, x1 + 4, d + 160, flume + 4, Sides(Beams, Boards, Beams)));
        foreach (double x in new double[] { x0 - 4, x1 - 4 })
            house.Add(LevelBuilder.Box(x, cy - 24, flume + 4, x + 8, d + 160, flume + 20, LevelBuilder.All(Boards)));
        foreach (double y in new double[] { d + 48, d + 144 })
            AddPost(house, (x0 + x1) / 2 - 6, y, -192, flume);
    }

    // A boathouse on stilts over the water: its front on the shore with a door, the floor two walkways along the sides
    // with the water between them for a boat, the back open to the lake; a gable to the water. Its floor (z 0 of the
    // frame) stands over the water; the stilts go 6 m down.
    static void BuildBoathouse(House house)
    {
        double w = house.Width, d = house.Depth, top = 88;
        // Stilts every 96 along both sides and the front, and the walk out to it from the shore.
        for (double y = 8; y <= d; y += 96)
            foreach (double x in new double[] { 4, w - 16 })
                AddPost(house, x, Math.Min(y, d - 12), -192, -8);
        house.Add(LevelBuilder.Box(0, -96, -8, w, 64, 0, Sides(Beams, Boards, Beams)));
        foreach (double x in new double[] { 12, w - 60 })
            house.Add(LevelBuilder.Box(x, 64, -8, x + 48, d, 0, Sides(Beams, Boards, Beams)));
        foreach (double x in new double[] { 4, w - 16 })
            AddPost(house, x, -92, -192, -8);

        AddWall(house, 0, 0, 12, d, 0, top, Planks);
        AddWall(house, w - 12, 0, w, d, 0, top, Planks);
        AddWall(house, 12, 0, w - 12, 12, 0, top, Planks);
        AddPicture(house, Door, 0, false, w / 2 - 20, 0, DoorWidth, DoorHeight, 1);
        // The back: open to the water under a beam.
        house.Add(LevelBuilder.Box(12, d - 12, top - 16, w - 12, d, top, LevelBuilder.All(Beams)));
        AddCeiling(house, 12, 12, w - 12, d, top);
        AddRoof(house, 0, 0, w, d, top, false, 1.1, 8, 16, Shingles, Planks);
        AddBoat(house, w / 2, 112);
    }

    // A rowing boat, hollow: a bottom of planks, sides of boards 3 thick round it (a pointed bow at +y), and a bench
    // across. Its stern middle at (x, y), its bottom at z -40 (sitting in the water under the floor of the boathouse).
    //
    //        bow
    //        /           the outline of the sides; the bottom is the same outline, a little smaller
    //       /  
    //      |    |  ===    the bench across the middle
    //      |____|
    //      stern
    static void AddBoat(House house, double x, double y)
    {
        double half = 36, bottom = -40, floor = -34, gunwale = -14;
        double[] outline = { x - half, y, x + half, y, x + half, y + 128, x, y + 172, x - half, y + 128 };
        house.Add(LevelBuilder.Frustum(new double[] { x - half + 4, y + 4, x + half - 4, y + 4, x + half - 4, y + 126, x,
                                                      y + 164, x - half + 4, y + 126 }, bottom, floor, 1.0, 0, 0,
                                       n => n.Z > 0.5 ? "Episode1/Floor_RottenPlanks" : Boards));
        int count = outline.Length / 2;
        for (int i = 0; i < count; i++)
        {
            int j = (i + 1) % count;
            house.Add(LevelBuilder.Beam('z', outline[i * 2], outline[i * 2 + 1], outline[j * 2], outline[j * 2 + 1], 4,
                                        bottom, gunwale, n => n.Z > 0.5 ? Beams : Boards));
        }
        house.Add(LevelBuilder.Box(x - half + 2, y + 72, floor + 10, x + half - 2, y + 84, floor + 13,
                                   LevelBuilder.All(Boards)));
    }

    // A stone bridge over a river, 28 m long: a road of cobbles 5 m wide between parapets, on three arches.
    //
    //   ________________________________________   deck (top at z 8, the street), parapets 1.2 m high
    //   |   .-''-.   ||   .-''-.   ||   .-''-.  |
    //   |  /      \  ||  /      \  ||  /      \ |   each arch a half ellipse from its springing (z -160) to its crown
    //   |_|        |_||_|        |_||_|        |_|   (z -40), the body over it cut into slices along the road
    //   abutment   pier          pier       abutment
    //
    // In its frame the road runs along y (from the front, y 0, to the far bank, y depth), x across.
    static void BuildBridge(House house)
    {
        double w = house.Width, length = house.Depth, deckBottom = -8, crown = -40, spring = -160, foot = -320;
        double abutment = 64, pier = 48, span = (length - 2 * abutment - 2 * pier) / 3;
        LevelBuilder.TextureChooser stone = Sides(Ashlar, Ashlar, Ashlar);

        house.Add(LevelBuilder.Box(0, 0, deckBottom, w, length, 8, n => n.Z > 0.5 ? Cobbles : Ashlar));
        foreach (double x in new double[] { 0, w - 24 })
        {
            house.Add(LevelBuilder.Box(x, 0, 8, x + 24, length, 8 + 32, Sides(Ashlar, Plinth, NoDraw)));
            house.Add(LevelBuilder.Box(x - 2, 0, 8 + 32, x + 26, length, 8 + 40, LevelBuilder.All(Plinth)));
        }
        house.Add(LevelBuilder.Box(0, 0, foot, w, abutment, deckBottom, stone));
        house.Add(LevelBuilder.Box(0, length - abutment, foot, w, length, deckBottom, stone));

        for (int k = 0; k < 3; k++)
        {
            double a0 = abutment + k * (span + pier), a1 = a0 + span;
            // The pier after the arch (the last arch ends at the far abutment), with cutwaters up and down the river.
            if (k < 2)
            {
                house.Add(LevelBuilder.Box(0, a1, foot, w, a1 + pier, deckBottom, stone));
                foreach (double side in new double[] { -1, 1 })
                {
                    double edge = side < 0 ? 0 : w;
                    house.Add(LevelBuilder.Prism('z', new double[] { edge, a1, edge, a1 + pier, edge + side * 32,
                                                                     a1 + pier / 2 }, foot, spring + 32, stone));
                }
            }
            // The body over the arch in 12 slices: each a quad whose bottom follows the ellipse.
            int slices = 12;
            for (int i = 0; i < slices; i++)
            {
                double y0 = a0 + span * i / slices, y1 = a0 + span * (i + 1) / slices;
                Func<double, double> arch = y =>
                {
                    double t = (y - (a0 + a1) / 2) / (span / 2);
                    return spring + (crown - spring) * Math.Sqrt(Math.Max(0, 1 - t * t));
                };
                house.Add(LevelBuilder.Prism('x', new double[] { y0, arch(y0), y1, arch(y1), y1, deckBottom, y0, deckBottom },
                                             0, w, stone));
            }
        }
    }
}
