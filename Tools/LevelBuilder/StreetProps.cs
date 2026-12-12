using System;
using System.Collections.Generic;
using System.Globalization;

// The props of the streets of the playable town (models of Tools/Blender/MakeStreetProps.py, misc_model entities), where
// people of a town leave them:
//   - against the walls of the houses: by the front a bench, a barrel, sacks, a bucket; along the sides a woodpile,
//     crates, barrels; the special buildings get more and their own (the warehouses crates and barrels, the mill sacks,
//     the smithy barrels and wood, the boathouses barrels and crates);
//   - a piece of fence behind some of the houses, closing the yard;
//   - wells by the streets, a bucket beside each, and broken carts left at the side of the streets.
// Nothing stands on a street, the square, the island or in the water (Town.IsClearForProp). A box of clip round every
// prop larger than a step, turned with it; the bench and the bucket are walked over. Drawn within DrawDistance meters.
// The same seed gives the same props every time.
public static class StreetProps
{
    // A prop: its model (Models/Props/<name>.glb), half its box in map units (across its front, front to back, up; as
    // MakeStreetProps.py prints them: Blender X, Y, Z), and whether characters bump into it.
    class Prop
    {
        public string Name;
        public double Across, Deep, Up;
        public bool IsSolid;
        public Prop(string name, double across, double deep, double up, bool isSolid)
        {
            Name = name; Across = across; Deep = deep; Up = up; IsSolid = isSolid;
        }
    }

    static readonly Prop Barrel = new Prop("Barrel", 9.8, 9.8, 14.4, true);
    static readonly Prop BarrelLying = new Prop("BarrelLying", 14.4, 9.8, 9.8, true);
    static readonly Prop Crate = new Prop("Crate", 11.5, 11.5, 11.5, true);
    static readonly Prop Crates = new Prop("Crates", 24.1, 12.4, 21.1, true);
    static readonly Prop Sacks = new Prop("Sacks", 17.1, 8.9, 14.2, true);
    static readonly Prop Woodpile = new Prop("Woodpile", 29.6, 11.1, 19.9, true);
    static readonly Prop Cart = new Prop("Cart", 32.5, 48.8, 20.8, true);
    static readonly Prop Well = new Prop("Well", 27.2, 25.4, 36.2, true);
    static readonly Prop Bench = new Prop("Bench", 22.4, 6.0, 7.8, false);
    static readonly Prop Fence = new Prop("Fence", 38.4, 2.8, 19.2, true);
    static readonly Prop Bucket = new Prop("Bucket", 5.3, 5.1, 6.5, false);

    // What stands by the front of a house, and along its sides (a prop listed twice is twice as likely).
    static readonly Prop[] FrontProps = { Bench, Bench, Bench, Barrel, Barrel, Sacks, Bucket, Crate };
    static readonly Prop[] SideProps = { Woodpile, Woodpile, Woodpile, Crates, Crates, Barrel, Barrel, BarrelLying, Crate };

    // The special buildings and their props.
    static readonly Dictionary<string, Prop[]> SpecialProps = new Dictionary<string, Prop[]> {
        { "Warehouse", new[] { Crates, Crates, Crate, Barrel, BarrelLying, Sacks } },
        { "Mill", new[] { Sacks, Sacks, Sacks, Barrel, Crate } },
        { "Smithy", new[] { Barrel, Barrel, Woodpile, Bucket, Crate } },
        { "Boathouse", new[] { BarrelLying, Crate, Crates, Barrel } } };

    // How many houses have props, and the chance of a fence behind a house.
    const double HouseChance = 0.75, FenceChance = 0.35;

    // The wells and the carts: how many, and how far apart at least (map units).
    const int WellCount = 4, CartCount = 3;
    const double WellApart = 1600, CartApart = 1920;

    const double DrawDistance = 60;

    static Random random;
    static List<Dictionary<string, string>> entities;
    static List<LevelBuilder.Brush> clips;

    public static void Run(string mapPath)
    {
        random = new Random(29);
        entities = new List<Dictionary<string, string>>();
        clips = new List<LevelBuilder.Brush>();
        placed.Clear();
        foreach (Town.Building b in Town.PlayableBuildings())
            AlongWalls(b);
        int wells = Scatter(Well, WellCount, WellApart, true), carts = Scatter(Cart, CartCount, CartApart, false);
        Dictionary<string, string> world = new Dictionary<string, string>();
        int areaCount;
        world["_grass_areas"] = GrassAreas(out areaCount);
        LevelBuilder.WriteLayer(mapPath, "Street props", clips, null, entities, null, null, world);
        Console.WriteLine("Grass of the town: " + areaCount + " rectangles");
        Console.WriteLine("Street props: " + entities.Count + " (" + wells + " wells, " + carts + " carts), " + clips.Count +
                          " boxes of clip");
    }

    // Whether a prop of radius (map units) may stand at (x, y) against owner (null: none): see Town.IsClearForProp, and
    // clear of the trees (Forest), the fires (Lights) and the props placed before.
    static bool IsFree(double x, double y, double radius, Town.Building owner)
    {
        if (!Town.IsClearForProp(x, y, radius, owner) || Forest.IsNearTree(x, y, radius) || Lights.IsNearFire(x, y, radius))
            return false;
        foreach (double[] p in placed)
            if (Math.Sqrt((p[0] - x) * (p[0] - x) + (p[1] - y) * (p[1] - y)) < radius + p[2]) return false;
        return true;
    }

    static readonly List<double[]> placed = new List<double[]>();

    // Places prop at (x, y) (map units), its front turned to angle (degrees), standing on the lowest ground under it; with
    // its box of clip if it is solid.
    static void Place(Prop prop, double x, double y, double angle)
    {
        CultureInfo c = CultureInfo.InvariantCulture;
        double reach = Math.Max(prop.Across, prop.Deep), ground = double.MaxValue;
        foreach (double[] d in new[] { new double[] { 0, 0 }, new double[] { reach, 0 }, new double[] { -reach, 0 },
                                       new double[] { 0, reach }, new double[] { 0, -reach } })
            ground = Math.Min(ground, Terrain.MeshHeight(x + d[0], y + d[1]));
        double rx = Math.Round(x), ry = Math.Round(y);
        placed.Add(new double[] { x, y, reach });
        entities.Add(LevelBuilder.Entity("misc_model", rx, ry, Math.Round(ground + prop.Up - 1, 1), "model",
                                         "Models/Props/" + prop.Name + ".glb", "angle", Math.Round(angle).ToString(c),
                                         "drawdistance", DrawDistance.ToString(c)));
        if (prop.IsSolid)
            // The box in the frame of the prop (its front along x), turned and moved with it.
            clips.Add(LevelBuilder.Rotated(LevelBuilder.Box(-prop.Deep, -prop.Across, ground - 8, prop.Deep, prop.Across,
                                                            ground + prop.Up * 2 - 1, LevelBuilder.All("Common/Clip")),
                                           Math.Round(angle), rx, ry, 0));
    }

    // ---------- against the walls ----------

    static void AlongWalls(Town.Building b)
    {
        Prop[] special;
        bool isSpecial = SpecialProps.TryGetValue(b.Template, out special);
        if (b.Template == "Bridge") return;
        double roll = random.NextDouble();
        int count = isSpecial ? 3 + random.Next(3) : roll < HouseChance ? 1 + random.Next(3) : 0;
        for (int i = 0; i < count; i++)
        {
            // An edge of the walls: 0 the front (corners 0-1), 1 the right side, 2 the back, 3 the left side.
            double e = random.NextDouble();
            int edge = e < 0.5 ? 0 : e < 0.7 ? 1 : e < 0.9 ? 3 : 2;
            Prop prop = isSpecial ? special[random.Next(special.Length)]
                      : edge == 0 ? FrontProps[random.Next(FrontProps.Length)] : SideProps[random.Next(SideProps.Length)];
            AgainstWall(b, edge, prop, 0.15 + 0.7 * random.NextDouble());
        }
        if (!isSpecial && random.NextDouble() < FenceChance)
            BehindHouse(b);
    }

    // The prop against edge of b, at t of the way along it (0..1), its back to the wall, its front out.
    static void AgainstWall(Town.Building b, int edge, Prop prop, double t)
    {
        double ax = b.Core[edge * 2], ay = b.Core[edge * 2 + 1];
        double bx = b.Core[(edge + 1) % 4 * 2], by = b.Core[(edge + 1) % 4 * 2 + 1];
        double length = Math.Sqrt((bx - ax) * (bx - ax) + (by - ay) * (by - ay));
        if (length < prop.Across * 2 + 32) return;
        // The way out of the wall: the edges go round the walls counterclockwise (see Town.Rectangle), so out is the
        // direction of the edge turned clockwise.
        double nx = (by - ay) / length, ny = -(bx - ax) / length;
        double out_ = prop.Deep + 3;
        double x = ax + (bx - ax) * t + nx * out_, y = ay + (by - ay) * t + ny * out_;
        if (!IsFree(x, y, Math.Max(prop.Across, prop.Deep), b)) return;
        Place(prop, x, y, Math.Atan2(ny, nx) * 180 / Math.PI);
    }

    // A piece of fence across the yard behind b, 1.5 m behind its back wall, parallel to it.
    static void BehindHouse(Town.Building b)
    {
        double ax = b.Core[4], ay = b.Core[5], bx = b.Core[6], by = b.Core[7];
        double length = Math.Sqrt((bx - ax) * (bx - ax) + (by - ay) * (by - ay));
        double nx = (by - ay) / length, ny = -(bx - ax) / length, behind = 48;
        double x = (ax + bx) / 2 + nx * behind, y = (ay + by) / 2 + ny * behind;
        double ux = (bx - ax) / length, uy = (by - ay) / length;
        foreach (double s in new[] { -Fence.Across, 0, Fence.Across })
            if (!IsFree(x + ux * s, y + uy * s, 16, null)) return;
        Place(Fence, x, y, Math.Atan2(ny, nx) * 180 / Math.PI);
    }

    // ---------- the grass of the town ----------

    // Where the ground of the town grows grass (the worldspawn property "_grass_areas", see World::GrassSettings): squares
    // of GrassCell nearer to a house of the playable town than GrassReach and than to any of the backdrop, joined along
    // the rows into rectangles "x0 y0 x1 y1" (map units).
    const double GrassCell = 512, GrassReach = 640;

    static string GrassAreas(out int count)
    {
        CultureInfo c = CultureInfo.InvariantCulture;
        System.Text.StringBuilder text = new System.Text.StringBuilder();
        count = 0;
        for (double y = -150 * 32; y < 222 * 32; y += GrassCell)
        {
            double start = double.NaN;
            for (double x = -263 * 32; x <= 302 * 32; x += GrassCell)
            {
                double cx = x + GrassCell / 2, cy = y + GrassCell / 2, near = Town.DistanceToBuildings(cx, cy, false);
                bool isIn = x < 302 * 32 && near < GrassReach && near < Town.DistanceToBuildings(cx, cy, true);
                if (isIn && double.IsNaN(start)) start = x;
                if (!isIn && !double.IsNaN(start))
                {
                    text.AppendFormat(c, "{0}{1} {2} {3} {4}", count == 0 ? "" : " ", start, y, x, y + GrassCell);
                    count++;
                    start = double.NaN;
                }
            }
        }
        return text.ToString();
    }

    // ---------- wells and carts ----------

    // count of prop at places by the streets of the playable town, at least apart from each other: a well with a bucket
    // beside it (withBucket), a cart turned at random. Returns how many were placed.
    static int Scatter(Prop prop, int count, double apart, bool withBucket)
    {
        double radius = Math.Max(prop.Across, prop.Deep) + 8;
        List<double[]> places = new List<double[]>();
        for (double y = -150 * 32; y < 222 * 32; y += 64)
            for (double x = -263 * 32; x < 302 * 32; x += 64)
            {
                if (Town.DistanceToBuildings(x, y, false) > 400 || Town.DistanceToBuildings(x, y, true) < 640) continue;
                // Clear itself, but by a street: not clear a little farther out.
                if (!IsFree(x, y, radius, null) || Town.IsClearForProp(x, y, radius + 64, null)) continue;
                places.Add(new double[] { x, y, random.NextDouble() });
            }
        places.Sort((p, q) => p[2].CompareTo(q[2]));

        List<double[]> chosen = new List<double[]>();
        foreach (double[] p in places)
        {
            if (chosen.Count == count) break;
            bool isFar = true;
            foreach (double[] q in chosen)
                if (Math.Sqrt((p[0] - q[0]) * (p[0] - q[0]) + (p[1] - q[1]) * (p[1] - q[1])) < apart) isFar = false;
            if (!isFar) continue;
            chosen.Add(p);
            double angle = random.NextDouble() * 360;
            Place(prop, p[0], p[1], angle);
            if (withBucket)
            {
                double a = angle * Math.PI / 180;
                Place(Bucket, p[0] + Math.Cos(a) * (radius + 10), p[1] + Math.Sin(a) * (radius + 10), angle);
            }
        }
        return chosen.Count;
    }
}
