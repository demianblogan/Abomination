using System;
using System.Collections.Generic;
using System.Globalization;

// The fires of the town on a foggy morning (level 1): the night is over, many of its fires have burnt out, some still burn.
// Light source entities (World/LightSources.h), each a model and its light:
//   - lampposts along the playable streets, one every LamppostSpacing on alternate sides, their arm over the street; only
//     LamppostLitChance of them still burn;
//   - braziers at the foot of the bridge to the island, on the corners of the square, and before the fronts of the
//     smithy, the warehouses, the merchants' houses and the mill; most of them burn;
//   - bonfires in the yards by the water: two still burn, two are out and only smoulder (a smoke entity over the ash).
// The lit windows of the houses are no lights: they only glow (see Houses.LitWindow).
// The same seed gives the same fires every time.
public static class Lights
{
    // Half heights of the models (map units, see Abomination.fgd): the entity stands at the middle of its model.
    const double LamppostHalfHeight = 42.1, BrazierHalfHeight = 18.9, BonfireHalfHeight = 9.4;

    // The post of a lamppost stands 10.4 units behind the middle of its model (see LightSources.cpp).
    const double PostBehind = 10.4;

    // Along a playable street (meters): a lamppost every LamppostSpacing, LamppostAside out of its edge.
    const double LamppostSpacing = 18, LamppostAside = 0.6, LamppostLitChance = 0.35;

    // The square (see Streets.SquareTop) and its braziers (map units): both sides of the foot of the bridge, and the
    // corners of the square.
    const double SquareTop = Terrain.Ground + 2;
    static readonly double[][] SquareBraziers = {
        new double[] { 200, -2030 }, new double[] { 568, -2030 }, new double[] { -160, -2080 }, new double[] { 1000, -2080 },
        new double[] { 1040, -3000 }, new double[] { -260, -2990 } };

    // The buildings with a brazier before their front, and how far before it (map units).
    static readonly string[] BrazierFronts = { "Smithy", "Warehouse", "C2", "C3", "Mill" };
    const double FrontDistance = 64;

    // The bonfires: by the water (map units from it), near the houses of the playable town, far apart.
    const double BonfireWaterMinimum = 96, BonfireWaterMaximum = 320, BonfireApart = 1600;
    const int BonfireCount = 4;

    // Where the fires stand (map units), for the props of the streets to keep clear of (see StreetProps.cs). Run first.
    public static readonly List<double[]> Placed = new List<double[]>();

    public static bool IsNearFire(double x, double y, double radius)
    {
        foreach (double[] p in Placed)
            if (Math.Sqrt((p[0] - x) * (p[0] - x) + (p[1] - y) * (p[1] - y)) < radius + 32) return true;
        return false;
    }

    public static void Run(string mapPath)
    {
        Placed.Clear();
        Random random = new Random(17);
        List<Dictionary<string, string>> entities = new List<Dictionary<string, string>>();
        int lampposts = Lampposts(entities, random), braziers = Braziers(entities, random);
        int bonfires = Bonfires(entities, random);
        LevelBuilder.WriteLayer(mapPath, "Town lights", new List<LevelBuilder.Brush>(), null, entities, null);
        int lit = 0;
        foreach (Dictionary<string, string> e in entities)
            if (e["classname"] != "smoke" && !e.ContainsKey("spawnflags")) lit++;
        Console.WriteLine("Town lights: " + lampposts + " lampposts, " + braziers + " braziers, " + bonfires +
                          " bonfires; " + lit + " of them burn");
    }

    static Dictionary<string, string> Fire(string className, double x, double y, double z, double angle, bool isOut)
    {
        CultureInfo c = CultureInfo.InvariantCulture;
        Dictionary<string, string> entity = LevelBuilder.Entity(className, Math.Round(x), Math.Round(y), Math.Round(z, 1),
                                                                "angle", Math.Round(angle).ToString(c));
        if (isOut) entity["spawnflags"] = "1";
        Placed.Add(new double[] { x, y });
        return entity;
    }

    // ---------- lampposts ----------

    static int Lampposts(List<Dictionary<string, string>> entities, Random random)
    {
        int count = 0;
        foreach (Streets.Path path in Streets.Paths())
        {
            if (path.IsBackdrop) continue;
            // Along the line (meters): a lamppost each time another LamppostSpacing is walked, starting half of it in.
            double walked = LamppostSpacing / 2;
            int side = 1;
            for (int i = 0; i + 1 < path.Line.Count; i++)
            {
                double[] a = path.Line[i], b = path.Line[i + 1];
                double dx = b[0] - a[0], dy = b[1] - a[1], length = Math.Sqrt(dx * dx + dy * dy);
                walked += length;
                if (walked < LamppostSpacing || length < 1e-6) continue;
                walked = 0;
                side = -side;
                // Across the street, out of its edge on this side: the post there, the arm reaching back over the street.
                double nx = -dy / length * side, ny = dx / length * side;
                double aside = (path.Width / 2 + LamppostAside) * 32;
                double postX = b[0] * 32 + nx * aside, postY = b[1] * 32 + ny * aside;
                if (!Town.IsClearOfBuildings(postX, postY, 24)) continue;
                double ground = Terrain.MeshHeight(postX, postY);
                double angle = Math.Atan2(-ny, -nx) * 180 / Math.PI;
                entities.Add(Fire("lamppost", postX - nx * PostBehind, postY - ny * PostBehind,
                                  ground + LamppostHalfHeight - 2, angle, random.NextDouble() >= LamppostLitChance));
                count++;
            }
        }
        return count;
    }

    // ---------- braziers ----------

    static int Braziers(List<Dictionary<string, string>> entities, Random random)
    {
        int count = 0;
        foreach (double[] p in SquareBraziers)
        {
            entities.Add(Fire("brazier", p[0], p[1], SquareTop + BrazierHalfHeight, 0, count == 3));
            count++;
        }
        foreach (double[] front in Town.Fronts(BrazierFronts))
        {
            double x = front[0] + front[2] * FrontDistance, y = front[1] + front[3] * FrontDistance;
            if (Terrain.DistanceToWater(x, y) < 32) continue;
            double ground = Terrain.DistanceToSquare(x, y) < 0 ? SquareTop : Terrain.MeshHeight(x, y);
            entities.Add(Fire("brazier", x, y, ground + BrazierHalfHeight, 0, random.NextDouble() < 0.3));
            count++;
        }
        return count;
    }

    // ---------- bonfires ----------

    static int Bonfires(List<Dictionary<string, string>> entities, Random random)
    {
        // Every place on a grid of 2 m by the water and near the playable houses, in a random order.
        List<double[]> places = new List<double[]>();
        for (double y = -150 * 32; y < 222 * 32; y += 64)
            for (double x = -263 * 32; x < 302 * 32; x += 64)
            {
                double water = Terrain.DistanceToWater(x, y);
                if (water < BonfireWaterMinimum || water > BonfireWaterMaximum) continue;
                if (Town.DistanceToBuildings(x, y, false) > 480 || Town.DistanceToBuildings(x, y, true) < 640) continue;
                if (!Town.IsClear(x, y, 48)) continue;
                places.Add(new double[] { x, y, random.NextDouble() });
            }
        places.Sort((p, q) => p[2].CompareTo(q[2]));

        List<double[]> chosen = new List<double[]>();
        foreach (double[] p in places)
        {
            if (chosen.Count == BonfireCount) break;
            bool isFar = true;
            foreach (double[] q in chosen)
                if (Math.Sqrt((p[0] - q[0]) * (p[0] - q[0]) + (p[1] - q[1]) * (p[1] - q[1])) < BonfireApart) isFar = false;
            if (isFar) chosen.Add(p);
        }

        CultureInfo c = CultureInfo.InvariantCulture;
        for (int i = 0; i < chosen.Count; i++)
        {
            double x = chosen[i][0], y = chosen[i][1];
            // The lowest ground under the ring, so no stone hangs in the air.
            double ground = double.MaxValue;
            foreach (double[] d in new[] { new double[] { 0, 0 }, new double[] { 18, 0 }, new double[] { -18, 0 },
                                           new double[] { 0, 18 }, new double[] { 0, -18 } })
                ground = Math.Min(ground, Terrain.MeshHeight(x + d[0], y + d[1]));
            bool isOut = i >= 2;
            entities.Add(Fire("bonfire", x, y, ground + BonfireHalfHeight - 1, random.NextDouble() * 360, isOut));
            if (isOut)
                entities.Add(LevelBuilder.Entity("smoke", Math.Round(x), Math.Round(y), Math.Round(ground + 6), "rate", "1.2",
                                                 "size", "1.2", "height", "2.5"));
        }
        return chosen.Count;
    }
}
