using System;
using System.Collections.Generic;
using System.Globalization;

// The trees of the town: as in an old town, they grow between the houses, in the yards and on the banks, everywhere the
// houses leave room (Town.IsClear: not on the water, the streets, the square, nor in a building). In two kinds:
//   - the playable town: the models of the courtyard (Props.TreeModels), trees and bushes, a box of clip round the trunk
//     of a tree, as in the courtyard (bushes are walked through). Drawn within DrawDistance of the eyes: farther away
//     the fog hides them;
//   - the backdrop beyond the rivers and on the hills, seen across the lake: flat trees, each two pictures of a dead tree
//     (Tools/Blender/MakeTreeCards.py) crossed at its trunk, standing upright. Each picture is a thin box of brushes, the
//     tree on both of its wide faces, the rest nodraw: they are part of the mesh of the level, no model of their own to
//     draw, lit by the lightmap (a luxel every 2 m: _lightmap_scale 16). The bake lets the light through the holes of
//     the pictures (see Application::CollectBakeScene), so a flat tree throws a thin shadow, not a square.
// A place is tried every Spacing (3 m, moved at random by up to half of it) within Reach of a house of its part of the
// town. The same seeds give the same trees every time.
public static class Forest
{
    static readonly string[] Cards = { "Episode1/Tree_DeadGnarled", "Episode1/Tree_DeadSlender", "Episode1/Tree_DeadTall" };
    const string NoDraw = "Common/NoDraw", Clip = "Common/Clip";

    // A picture is 256 units square at scale 1 (8 m), the foot of the trunk in the middle of its bottom edge; a flat tree
    // is scaled between these, and sunk this deep into the ground (the ground under it slopes).
    const double CardSize = 256, MinimumScale = 0.8, MaximumScale = 1.2, Sink = 16;

    // The places tried (map units), how far from a house (map units, 12 m), and what grows there: a tree with
    // TreeChance, else a bush with BushChance (the backdrop has no bushes: too small to see across the lake).
    const double Spacing = 96, Reach = 384, TreeChance = 0.2, BushChance = 0.3, BackdropTreeChance = 0.55;

    // How far from the eyes the models are drawn (meters): across the lake from the square, as far as the fog lets see.
    const double DrawDistance = 120;

    // The edges of the plan (meters).
    const double PlanLeft = -263, PlanRight = 302, PlanSouth = -150, PlanNorth = 222;

    // Where the trees stand (meters) and what they are, for the plan (AddToPlan): 0..2 a tree of the town, 3..4 a bush,
    // 5 a flat tree.
    static readonly List<double[]> planned = new List<double[]>();

    // Draws the trees onto the plan of the town (Town.WritePlan wrote it): a dark green dot a tree, a light one a bush, a
    // grey-green one a flat tree of the backdrop.
    public static void AddToPlan(string svgPath)
    {
        planned.Clear();
        BackdropTrees();
        TownTrees(new List<LevelBuilder.Brush>());
        CultureInfo c = CultureInfo.InvariantCulture;
        System.Text.StringBuilder dots = new System.Text.StringBuilder();
        foreach (double[] t in planned)
            dots.AppendFormat(c, "<circle cx='{0:0.#}' cy='{1:0.#}' r='{2}' fill='{3}'/>\n", t[0], -t[1],
                              t[2] < 3 ? 1.6 : t[2] < 5 ? 0.8 : 1.6, t[2] < 3 ? "#1e3a1a" : t[2] < 5 ? "#7fae5a" : "#4f6a3c");
        string svg = System.IO.File.ReadAllText(svgPath);
        System.IO.File.WriteAllText(svgPath, svg.Replace("</svg>", dots + "</svg>"));
        Console.WriteLine("Trees on the plan: " + planned.Count);
    }

    // Whether a tree or bush of the playable town stands within radius (map units) of (x, y): the props of the streets keep
    // clear of them (see StreetProps.cs). Run first.
    public static bool IsNearTree(double x, double y, double radius)
    {
        foreach (double[] t in planned)
            if (t[2] < 5 && Math.Sqrt((t[0] * 32 - x) * (t[0] * 32 - x) + (t[1] * 32 - y) * (t[1] * 32 - y)) < radius + 24)
                return true;
        return false;
    }

    public static void Run(string mapPath)
    {
        planned.Clear();
        List<LevelBuilder.Brush> flat = BackdropTrees();
        Dictionary<string, string> coarse = new Dictionary<string, string>();
        coarse["_lightmap_scale"] = "16";
        LevelBuilder.WriteLayer(mapPath, "Backdrop trees", flat, null, null, null, coarse);

        List<LevelBuilder.Brush> clips = new List<LevelBuilder.Brush>();
        List<Dictionary<string, string>> models = TownTrees(clips);
        LevelBuilder.WriteLayer(mapPath, "Town trees", clips, null, models, null);
        Console.WriteLine("Trees: the town " + models.Count + " trees and bushes, the backdrop " + flat.Count / 2 +
                          " flat trees (" + flat.Count + " brushes)");
    }

    // Every place tried: (x, y) in map units, moved at random, and a number 0..1 for what grows there.
    static IEnumerable<double[]> Places(Random random)
    {
        for (double y = PlanSouth * 32; y < PlanNorth * 32; y += Spacing)
            for (double x = PlanLeft * 32; x < PlanRight * 32; x += Spacing)
                yield return new double[] { x + (random.NextDouble() - 0.5) * Spacing,
                                            y + (random.NextDouble() - 0.5) * Spacing, random.NextDouble() };
    }

    // ---------- the playable town: models ----------

    // The models of the trees and bushes of the playable town (misc_model entities), and the boxes of clip round the
    // trunks of the trees into clips.
    static List<Dictionary<string, string>> TownTrees(List<LevelBuilder.Brush> clips)
    {
        Random random = new Random(9);
        List<Dictionary<string, string>> models = new List<Dictionary<string, string>>();
        CultureInfo c = CultureInfo.InvariantCulture;
        foreach (double[] place in Places(random))
        {
            double x = place[0], y = place[1], roll = place[2];
            int kind = roll < TreeChance ? random.Next(3) : roll < TreeChance + BushChance ? 3 + random.Next(2) : -1;
            double angle = Math.Round(random.NextDouble() * 360);
            if (kind < 0 || Town.DistanceToBuildings(x, y, false) > Reach) continue;
            // Nearer the backdrop than the playable town: its flat trees grow there.
            if (Town.DistanceToBuildings(x, y, true) < Town.DistanceToBuildings(x, y, false)) continue;
            // A tree needs room for its trunk and roots (its crown may reach over a roof); a bush only for itself.
            if (!Town.IsClear(x, y, kind < 3 ? 24 : 16)) continue;
            // The lowest ground round the trunk, so no root hangs in the air on a slope.
            double ground = double.MaxValue;
            foreach (double[] d in new[] { new double[] { 0, 0 }, new double[] { 24, 0 }, new double[] { -24, 0 },
                                           new double[] { 0, 24 }, new double[] { 0, -24 } })
                ground = Math.Min(ground, Terrain.MeshHeight(x + d[0], y + d[1]));
            double rx = Math.Round(x), ry = Math.Round(y);
            planned.Add(new double[] { x / 32, y / 32, kind });
            models.Add(LevelBuilder.Entity("misc_model", rx, ry, Math.Round(ground + Props.TreeHalfHeights[kind] - 2, 1),
                                           "model", "Models/Props/" + Props.TreeModels[kind] + ".glb", "angle",
                                           angle.ToString(c), "drawdistance", DrawDistance.ToString(c), "windsway",
                                           Props.WindSways[kind].ToString(c)));
            double halfWidth = Props.TrunkHalfWidths[kind];
            if (halfWidth > 0)
                clips.Add(LevelBuilder.Box(rx - halfWidth, ry - halfWidth, ground - 16, rx + halfWidth, ry + halfWidth,
                                           ground + Props.TrunkHeights[kind], LevelBuilder.All(Clip)));
        }
        return models;
    }

    // ---------- the backdrop: flat trees ----------

    static List<LevelBuilder.Brush> BackdropTrees()
    {
        Random random = new Random(5);
        List<LevelBuilder.Brush> brushes = new List<LevelBuilder.Brush>();
        foreach (double[] place in Places(random))
        {
            double x = place[0], y = place[1];
            string card = Cards[random.Next(Cards.Length)];
            double scale = MinimumScale + (MaximumScale - MinimumScale) * random.NextDouble();
            double angle = random.NextDouble() * 180;
            if (place[2] >= BackdropTreeChance || Town.DistanceToBuildings(x, y, true) > Reach) continue;
            if (Town.DistanceToBuildings(x, y, false) <= Town.DistanceToBuildings(x, y, true)) continue;
            if (!Town.IsClear(x, y, 24)) continue;
            planned.Add(new double[] { x / 32, y / 32, 5 });
            AddFlatTree(brushes, x, y, Terrain.MeshHeight(x, y) - Sink, card, scale, angle);
        }
        return brushes;
    }

    // A flat tree: two pictures crossed at the trunk at (x, y), its foot at z, turned by angle degrees.
    //
    //   from above:   \ /      each picture a box 2 thick, CardSize * scale wide and high: the picture on its two wide
    //                  X       faces (the box built along x round the origin, then turned and moved with the textures,
    //                 / \      LevelBuilder.Rotated), nodraw on its edges, top and bottom.
    static void AddFlatTree(List<LevelBuilder.Brush> brushes, double x, double y, double z, string card, double scale,
                            double angle)
    {
        double half = CardSize * scale / 2, top = CardSize * scale;
        for (int k = 0; k < 2; k++)
        {
            LevelBuilder.Brush box = LevelBuilder.Box(-half, -1, 0, half, 1, top, n => Math.Abs(n.Y) > 0.5 ? card : NoDraw);
            foreach (LevelBuilder.Face face in box.Faces)
            {
                if (face.Texture != card) continue;
                // The walls facing y: u along x, v down z (LevelBuilder.TextureAxes); pixel 0 at the left edge and the top.
                face.ScaleU = face.ScaleV = scale;
                face.OffsetU = half / scale;
                face.OffsetV = top / scale;
            }
            brushes.Add(LevelBuilder.Rotated(box, angle + 90 * k, x, y, z));
        }
    }
}
