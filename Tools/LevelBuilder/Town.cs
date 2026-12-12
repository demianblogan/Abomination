using System;
using System.Collections.Generic;

// The town: the houses of Houses.cs and the buildings of Outbuildings.cs laid along the crooked streets of Streets.cs,
// by the same rules as the plan (Build/Plans/LevelExpansion.html):
//   1. what has a place of its own first: the two stone bridges over the rivers, the mill with its wheel in the west
//      river, the boathouses on the shores;
//   2. then along every street, on each side, house after house: its front to the street, a little off it, not quite
//      parallel to it; now and then a gap between two houses, now and then a shed behind one;
//   3. the square first (the houses round it face it), then the streets where the player goes, then the backdrop;
//   4. at last the special buildings take the place of the house nearest to where the plan wants them: the tavern
//      and the smithy on the square, the merchant's house on its corner, the warehouses at the landing.
// A house goes only where it is free: not in the water, not on the island or the bridge, not on the square, not on any
// street and not over another building.
//
// Every house stands on its plinth at the height of the highest corner of its ground (the plinth goes 6 m down on the
// low side). The houses of the backdrop are the simple ones (Houses.BuildSimple): only seen from afar.
//
// The same seed gives the same town every time; meters in the plan, map units (32 to the meter) here.
public static class Town
{
    // A building as laid out: its template, the middle of its front and the angle it is turned by (radians; see
    // Houses.Build: its back is towards (-sin angle, cos angle)), its floor, and whether it is backdrop.
    public class Building
    {
        public string Template;
        public double X, Y, Angle, Floor;
        public bool IsBackdrop, IsSpecial;
        public double[] Core, Extended;   // the corners (x, y) of the walls, and of all that sticks out
    }

    // What sticks out of a template past its walls: { left, right, front, back } in map units (the eaves, a jetty, the
    // stair of B2, the cart before the warehouse, the annex and the wheel of the mill, the walk to the boathouse).
    static double[] Extra(string template)
    {
        switch (template)
        {
            case "B2": return new double[] { 4, 52, 56, 4 };
            case "C1": case "C3": return new double[] { 4, 4, 64, 4 };
            case "Warehouse": return new double[] { 4, 4, 136, 4 };
            case "Mill": return new double[] { 124, 72, 108, 4 };
            case "Boathouse": return new double[] { 4, 4, 100, 4 };
            case "Bridge": return new double[] { 40, 40, 0, 0 };
            default: return new double[] { 4, 4, 40, 4 };
        }
    }

    // The edges of the plan (meters): nothing is built beyond them.
    const double PlanLeft = -263, PlanRight = 302, PlanSouth = -150, PlanNorth = 222;

    static Random random;
    static List<Building> buildings;
    static List<Streets.Path> paths;

    static double Range(double a, double b) { return a + (b - a) * random.NextDouble(); }

    public static void Run(string mapPath)
    {
        LayOut();
        Write(mapPath);
    }

    // The plan of the town from above, to check it without the game (see Preview.ps1 -Set town): the water, the island
    // and the square grey, the streets brown, the walls of the buildings dark (red the special ones, pale the backdrop),
    // what sticks out of them outlined.
    public static void WritePlan(string svgPath)
    {
        LayOut();
        System.Text.StringBuilder svg = new System.Text.StringBuilder();
        System.Globalization.CultureInfo c = System.Globalization.CultureInfo.InvariantCulture;
        // Meters, y up: the view box upside down (SVG has y down).
        svg.AppendFormat(c, "<svg xmlns='http://www.w3.org/2000/svg' viewBox='{0} {1} {2} {3}' width='{4}' height='{5}' " +
                         "style='background:#6b7a5e'>\n", PlanLeft, -PlanNorth, PlanRight - PlanLeft, PlanNorth - PlanSouth,
                         (PlanRight - PlanLeft) * 4, (PlanNorth - PlanSouth) * 4);
        // The water: a dot every 2 m where it is.
        for (double y = PlanSouth; y < PlanNorth; y += 2)
            for (double x = PlanLeft; x < PlanRight; x += 2)
            {
                string fill = Terrain.DistanceToIsland(x * 32, y * 32) <= 0 ? "#9a9a90"
                            : Terrain.DistanceToWater(x * 32, y * 32) < 0 ? "#3d5a6b"
                            : Terrain.DistanceToSquare(x * 32, y * 32) < 0 ? "#b0a898" : null;
                if (fill != null)
                    svg.AppendFormat(c, "<rect x='{0}' y='{1}' width='2.05' height='2.05' fill='{2}'/>\n", x, -y - 2, fill);
            }
        foreach (Streets.Path path in paths)
        {
            svg.Append("<polyline fill='none' stroke='" + (path.IsBackdrop ? "#8a7560" : "#a0825a") + "' stroke-width='");
            svg.Append(path.Width.ToString(c) + "' stroke-linejoin='round' points='");
            foreach (double[] p in path.Line) svg.AppendFormat(c, "{0:0.#},{1:0.#} ", p[0], -p[1]);
            svg.Append("'/>\n");
        }
        foreach (Building b in buildings)
        {
            string fill = b.IsBackdrop ? "#5a5048" : b.IsSpecial ? "#a03028" : "#2a2420";
            svg.Append("<polygon fill='none' stroke='#000' stroke-width='0.15' points='" + Points(b.Extended, c) + "'/>\n");
            svg.Append("<polygon fill='" + fill + "' points='" + Points(b.Core, c) + "'><title>" + b.Template +
                       "</title></polygon>\n");
            // The front: a light line.
            svg.AppendFormat(c, "<line x1='{0:0.##}' y1='{1:0.##}' x2='{2:0.##}' y2='{3:0.##}' " +
                             "stroke='#e8d8a0' stroke-width='0.4'/>\n",
                             b.Core[0] / 32, -b.Core[1] / 32, b.Core[2] / 32, -b.Core[3] / 32);
        }
        svg.Append("</svg>\n");
        System.IO.File.WriteAllText(svgPath, svg.ToString());
        Console.WriteLine("Town plan: " + buildings.Count + " buildings, written to " + svgPath);
        foreach (Building b in buildings)
            if (b.IsSpecial)
                Console.WriteLine(string.Format(c, "  {0} at {1:0}, {2:0} m, floor {3}", b.Template, b.X / 32, b.Y / 32,
                                                b.Floor));
    }

    static string Points(double[] corners, System.Globalization.CultureInfo c)
    {
        string text = "";
        for (int i = 0; i < 4; i++)
            text += string.Format(c, "{0:0.##},{1:0.##} ", corners[i * 2] / 32, -corners[i * 2 + 1] / 32);
        return text;
    }

    static void LayOut()
    {
        random = new Random(11);
        buildings = new List<Building>();
        paths = Streets.Paths();

        PlaceBridge(156, 18, 0.08);
        PlaceBridge(-136, 76, -0.1);
        PlaceMill(-108, 61);
        foreach (double[] spot in new double[][] { new double[] { -44, -60 }, new double[] { 68, -56 },
                                                   new double[] { 100, -46 }, new double[] { -88, -30 },
                                                   new double[] { -96, 10 } })
            PlaceBoathouse(spot[0], spot[1]);

        // The square: along each edge, on its outer side, with no street width (the houses stand at its edge).
        double[][] square = Terrain.Square;
        double middleX = 0, middleY = 0;
        foreach (double[] p in square) { middleX += p[0] / square.Length; middleY += p[1] / square.Length; }
        for (int i = 0; i < square.Length; i++)
        {
            double[] a = square[i], b = square[(i + 1) % square.Length];
            double angle = Math.Atan2(b[1] - a[1], b[0] - a[0]);
            double toMiddle = -Math.Sin(angle) * (middleX - (a[0] + b[0]) / 2) +
                              Math.Cos(angle) * (middleY - (a[1] + b[1]) / 2);
            LineStreet(new List<double[]> { a, b }, 0, false, new int[] { toMiddle > 0 ? -1 : 1 });
        }
        foreach (Streets.Path path in paths) if (!path.IsBackdrop) LineStreet(path.Line, path.Width, false, new[] { 1, -1 });
        foreach (Streets.Path path in paths) if (path.IsBackdrop) LineStreet(path.Line, path.Width, true, new[] { 1, -1 });

        Special(-20, -84, "C3");
        Special(-16, -66, "Smithy");
        Special(42, -80, "C2");
        Special(150, -4, "Warehouse");
        Special(180, -4, "Warehouse");
    }

    static void Write(string mapPath)
    {

        // The brushes, in three layers by how far apart their luxels are (the lightmap does not hold all of the town at
        // the finest): round the square, where the battle is, 25 cm; the rest of the playable town 50 cm; the backdrop a
        // meter (as the ground).
        List<LevelBuilder.Brush> square = new List<LevelBuilder.Brush>(), town = new List<LevelBuilder.Brush>();
        List<LevelBuilder.Brush> backdrop = new List<LevelBuilder.Brush>();
        int seed = 100, playableCount = 0;
        foreach (Building b in buildings)
        {
            double degrees = b.Angle * 180 / Math.PI;
            if (b.IsBackdrop) backdrop.AddRange(Houses.BuildSimple(b.Template, b.X, b.Y, b.Floor, degrees));
            else
            {
                double middleX = (b.Core[0] + b.Core[4]) / 2, middleY = (b.Core[1] + b.Core[5]) / 2;
                bool isAtSquare = Terrain.DistanceToSquare(middleX, middleY) < SquareReach;
                (isAtSquare ? square : town).AddRange(Houses.Build(b.Template, b.X, b.Y, b.Floor, degrees, seed++));
                playableCount++;
            }
        }
        LevelBuilder.WriteLayer(mapPath, "Town square", square, null, null, null, Scale("2"));
        LevelBuilder.WriteLayer(mapPath, "Town", town, null, null, null, Scale("4"));
        LevelBuilder.WriteLayer(mapPath, "Backdrop town", backdrop, null, null, null, Scale("8"));
        Console.WriteLine("Town: " + playableCount + " buildings (" + (square.Count + town.Count) + " brushes, " +
                          square.Count + " of them round the square), backdrop " +
                          (buildings.Count - playableCount) + " (" + backdrop.Count + " brushes)");
    }

    // How far from the square a house is lit as finely as the square (map units: 40 m).
    const double SquareReach = 1280;

    static Dictionary<string, string> Scale(string scale)
    {
        Dictionary<string, string> properties = new Dictionary<string, string>();
        properties["_lightmap_scale"] = scale;
        return properties;
    }

    // ---------- laying out ----------

    // A building of the template with the middle of its front at (x, y) (map units), its back towards (-sin a, cos a).
    static Building Make(string template, double x, double y, double angle, bool isBackdrop)
    {
        double[] size = Houses.Size(template), extra = Extra(template);
        Building b = new Building { Template = template, X = x, Y = y, Angle = angle, IsBackdrop = isBackdrop,
                                    IsSpecial = Array.IndexOf(Houses.Templates, template) < 0 && template != "Shed" };
        b.Core = Rectangle(x, y, angle, -size[0] / 2, size[0] / 2, 0, size[1]);
        b.Extended = Rectangle(x, y, angle, -size[0] / 2 - extra[0], size[0] / 2 + extra[1], -extra[2], size[1] + extra[3]);
        // The floor: at the highest corner of the ground under the walls (and under the steps before the door).
        double floor = double.MinValue;
        double[] probes = Rectangle(x, y, angle, -size[0] / 2, size[0] / 2, -24, size[1]);
        for (int i = 0; i < 4; i++) floor = Math.Max(floor, Terrain.MeshHeight(probes[i * 2], probes[i * 2 + 1]));
        b.Floor = Math.Round(floor);
        return b;
    }

    // The corners of a rectangle in the frame of a building: x from x0 to x1 along its front, y from y0 to y1 back.
    static double[] Rectangle(double x, double y, double angle, double x0, double x1, double y0, double y1)
    {
        double cos = Math.Cos(angle), sin = Math.Sin(angle);
        double[][] local = { new[] { x0, y0 }, new[] { x1, y0 }, new[] { x1, y1 }, new[] { x0, y1 } };
        double[] corners = new double[8];
        for (int i = 0; i < 4; i++)
        {
            corners[i * 2] = x + local[i][0] * cos - local[i][1] * sin;
            corners[i * 2 + 1] = y + local[i][0] * sin + local[i][1] * cos;
        }
        return corners;
    }

    // Along a line of the plan (meters), on the given sides (1 left of the way it runs, -1 right), house after house.
    static void LineStreet(List<double[]> line, double width, bool isBackdrop, int[] sides)
    {
        double[] lengths = new double[line.Count];
        for (int i = 1; i < line.Count; i++)
            lengths[i] = lengths[i - 1] + Math.Sqrt(Square(line[i][0] - line[i - 1][0]) + Square(line[i][1] - line[i - 1][1]));
        double total = lengths[line.Count - 1];
        foreach (int side in sides)
        {
            double s = Range(0, 3);
            while (s < total - 4)
            {
                string template = TypeFor(isBackdrop);
                double houseWidth = Houses.Size(template)[0] / 32;
                double[] at = At(line, lengths, Math.Min(s + houseWidth / 2, total));
                double angle = at[2] + Range(-0.12, 0.12);
                double off = width / 2 + Range(0.3, 2.0);
                double nx = -Math.Sin(at[2]) * side, ny = Math.Cos(at[2]) * side;
                double x = (at[0] + nx * off) * 32, y = (at[1] + ny * off) * 32;
                // The back of the house away from the street: (-sin a, cos a) along the normal.
                double facing = Math.Atan2(-nx, ny) + (angle - at[2]);
                Building house = Make(template, x, y, facing, isBackdrop);
                if (IsFree(house, null))
                {
                    buildings.Add(house);
                    if (random.NextDouble() < 0.45) AddShed(house, isBackdrop);
                    s += houseWidth + (random.NextDouble() < 0.2 ? Range(1, 3) : Range(0.1, 0.6));
                }
                else s += 1.5;
            }
        }
    }

    // A shed behind a house: a few meters behind its back, shifted along it, turned a little.
    static void AddShed(Building house, bool isBackdrop)
    {
        double[] size = Houses.Size(house.Template);
        double back = size[1] + Range(1, 4) * 32, shift = Range(-size[0] / 3, size[0] / 3);
        double cos = Math.Cos(house.Angle), sin = Math.Sin(house.Angle);
        double x = house.X + shift * cos - back * sin, y = house.Y + shift * sin + back * cos;
        Building shed = Make("Shed", x, y, house.Angle + Range(-0.4, 0.4), isBackdrop);
        if (IsFree(shed, null)) buildings.Add(shed);
    }

    // The point at distance s along the line (meters) and the direction the line runs there (radians).
    static double[] At(List<double[]> line, double[] lengths, double s)
    {
        int i = 1;
        while (i < line.Count - 1 && lengths[i] < s) i++;
        double t = (s - lengths[i - 1]) / Math.Max(lengths[i] - lengths[i - 1], 1e-6);
        double[] a = line[i - 1], b = line[i];
        return new double[] { a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, Math.Atan2(b[1] - a[1], b[0] - a[0]) };
    }

    // The template of a house: on the playable streets a quarter of one storey, half of two, a quarter of three; in the
    // backdrop only the tall ones (they show over the houses in front of them).
    static string TypeFor(bool isBackdrop)
    {
        double r = random.NextDouble();
        string[] pick = isBackdrop ? (r < 0.5 ? new[] { "C1", "C2", "C3" } : new[] { "B1", "B2", "B3" })
                                   : r < 0.25 ? new[] { "A1", "A2", "A3" } : r < 0.75 ? new[] { "B1", "B2", "B3" }
                                   : new[] { "C1", "C2", "C3" };
        return pick[random.Next(pick.Length)];
    }

    // ---------- buildings with places of their own ----------

    // A stone bridge over a river, its middle at (x, y) (meters), its road turned by angle from the north.
    static void PlaceBridge(double x, double y, double angle)
    {
        double length = Houses.Size("Bridge")[1];
        double fx = x * 32 + Math.Sin(angle) * length / 2, fy = y * 32 - Math.Cos(angle) * length / 2;
        Building bridge = Make("Bridge", fx, fy, angle, false);
        // Its deck (8 over its floor) level with the higher of the two banks.
        double far = Terrain.MeshHeight(fx - Math.Sin(angle) * length, fy + Math.Cos(angle) * length);
        bridge.Floor = Math.Round(Math.Max(Terrain.MeshHeight(fx, fy), far)) - 8;
        buildings.Add(bridge);
    }

    // The mill: on the south bank of the west river at x (meters), its front to the east and its right side, with the
    // wheel, to the north: that wall on the edge of the water, the wheel in the river.
    static void PlaceMill(double x, double y)
    {
        double[] size = Houses.Size("Mill");
        double px = x * 32, py = y * 32;
        for (int step = 0; step < 200 && Terrain.DistanceToWater(px, py) > 0; step++) py += 8;
        // The middle of the front: half the depth east of the middle, which is half the width south of the edge (the
        // turned frame: its x along +y, its back to the west).
        buildings.Add(Make("Mill", px + size[1] / 2, py - size[0] / 2, Math.PI / 2, false));
    }

    // A boathouse near (x, y) (meters): out over the nearest water, its front on the shore, its floor 1.5 m over the water.
    static void PlaceBoathouse(double x, double y)
    {
        // Towards the water: the way the distance to it falls fastest.
        double px = x * 32, py = y * 32, h = 16;
        double gx = Terrain.DistanceToWater(px + h, py) - Terrain.DistanceToWater(px - h, py);
        double gy = Terrain.DistanceToWater(px, py + h) - Terrain.DistanceToWater(px, py - h);
        double length = Math.Sqrt(gx * gx + gy * gy), ux = -gx / length, uy = -gy / length;
        for (int step = 0; step < 200 && Terrain.DistanceToWater(px, py) > 0; step++) { px += ux * 8; py += uy * 8; }
        // Its front a meter back from the edge of the water (the street along the shore is a few meters behind).
        Building boathouse = Make("Boathouse", px - ux * 32, py - uy * 32, Math.Atan2(-ux, uy), false);
        boathouse.Floor = Terrain.Water + 48;
        if (IsFree(boathouse, null, true)) buildings.Add(boathouse);
    }

    // A special building in the place of the house nearest to (x, y) (meters) where it fits: the house goes, and the
    // houses and sheds round it that it would stand on (a warehouse is twice as wide as most houses).
    static void Special(double x, double y, string template)
    {
        List<Building> candidates = buildings.FindAll(b => !b.IsBackdrop && Array.IndexOf(Houses.Templates, b.Template) >= 0);
        candidates.Sort((a, b) => Distance(a, x, y).CompareTo(Distance(b, x, y)));
        for (int i = 0; i < Math.Min(12, candidates.Count); i++)
        {
            Building old = candidates[i];
            Building replacement = Make(template, old.X, old.Y, old.Angle, false);
            replacement.IsSpecial = true;
            List<Building> ignored = buildings.FindAll(b => !b.IsBackdrop && !b.IsSpecial &&
                                                            Overlap(b.Extended, replacement.Extended));
            ignored.Add(old);
            if (!IsFree(replacement, ignored)) continue;
            foreach (Building gone in ignored) buildings.Remove(gone);
            buildings.Add(replacement);
            return;
        }
        Console.WriteLine("Town: no place for " + template + " near " + x + ", " + y);
    }

    static double Distance(Building b, double x, double y)
    {
        double cx = (b.Core[0] + b.Core[4]) / 2 / 32, cy = (b.Core[1] + b.Core[5]) / 2 / 32;
        return Math.Sqrt(Square(cx - x) + Square(cy - y));
    }

    // ---------- is it free ----------

    static bool IsFree(Building b, List<Building> ignored) { return IsFree(b, ignored, false); }

    // Whether the building has room: its walls (corners, middles of the edges, middle) inside the plan, on land (a
    // boathouse, standing in the water, only its front), off the island, the square and every street; all of it clear of
    // every other building.
    static bool IsFree(Building b, List<Building> ignored, bool inWater)
    {
        List<double[]> probes = new List<double[]>();
        double mx = 0, my = 0;
        for (int i = 0; i < 4; i++)
        {
            int j = (i + 1) % 4;
            probes.Add(new[] { b.Core[i * 2], b.Core[i * 2 + 1] });
            probes.Add(new[] { (b.Core[i * 2] + b.Core[j * 2]) / 2, (b.Core[i * 2 + 1] + b.Core[j * 2 + 1]) / 2 });
            mx += b.Core[i * 2] / 4;
            my += b.Core[i * 2 + 1] / 4;
        }
        probes.Add(new[] { mx, my });
        bool isBridge = b.Template == "Bridge";
        for (int k = 0; k < probes.Count; k++)
        {
            double x = probes[k][0], y = probes[k][1];
            if (x < PlanLeft * 32 || x > PlanRight * 32 || y < PlanSouth * 32 || y > PlanNorth * 32) return false;
            // On land: a boathouse only with its front (the first two corners and the middle between them).
            bool front = k < 2;
            if (!isBridge && !inWater && Terrain.DistanceToWater(x, y) < 48) return false;
            if (inWater && front && Terrain.DistanceToWater(x, y) < 0) return false;
            if (Terrain.DistanceToIsland(x, y) < 96) return false;
            if (Terrain.DistanceToSquare(x, y) < 24) return false;
            foreach (Streets.Path path in paths)
                for (int i = 0; i + 1 < path.Line.Count; i++)
                    if (SegmentDistance(x / 32, y / 32, path.Line[i], path.Line[i + 1]) < path.Width / 2 + 0.3) return false;
        }
        foreach (Building other in buildings)
            if ((ignored == null || !ignored.Contains(other)) && Overlap(b.Extended, other.Extended)) return false;
        return true;
    }

    // How far the point is from the segment a-b (meters).
    static double SegmentDistance(double x, double y, double[] a, double[] b)
    {
        double ex = b[0] - a[0], ey = b[1] - a[1], length2 = ex * ex + ey * ey;
        double t = length2 > 0 ? Math.Max(0, Math.Min(1, ((x - a[0]) * ex + (y - a[1]) * ey) / length2)) : 0;
        return Math.Sqrt(Square(x - a[0] - ex * t) + Square(y - a[1] - ey * t));
    }

    // Whether two convex quadrilaterals overlap: they do unless some edge of one has all of the other on its outer side
    // (the separating axis test: for convex shapes one of their own edges always separates them if anything does).
    static bool Overlap(double[] p, double[] q)
    {
        return !Separates(p, q) && !Separates(q, p);
    }

    static bool Separates(double[] p, double[] q)
    {
        // p goes round one way: the sign of its area says which side of its edges is inside.
        double area = 0;
        for (int i = 0; i < 4; i++) { int j = (i + 1) % 4; area += p[i * 2] * p[j * 2 + 1] - p[j * 2] * p[i * 2 + 1]; }
        for (int i = 0; i < 4; i++)
        {
            int j = (i + 1) % 4;
            double ex = p[j * 2] - p[i * 2], ey = p[j * 2 + 1] - p[i * 2 + 1];
            bool allOutside = true;
            for (int k = 0; k < 4 && allOutside; k++)
            {
                double cross = ex * (q[k * 2 + 1] - p[i * 2 + 1]) - ey * (q[k * 2] - p[i * 2]);
                if (cross * area > 0) allOutside = false;
            }
            if (allOutside) return true;
        }
        return false;
    }

    static double Square(double v) { return v * v; }

    // ---------- for the trees (see Forest.cs) ----------

    // Whether a tree may stand at (x, y) (map units) with margin round it (map units): on land, off the island, the
    // square and the streets, and clear of every building with all that sticks out of it. The town must be laid out
    // (Run first).
    public static bool IsClear(double x, double y, double margin)
    {
        if (Terrain.DistanceToWater(x, y) < margin || Terrain.DistanceToIsland(x, y) < margin + 64 ||
            Terrain.DistanceToSquare(x, y) < margin)
            return false;
        foreach (Streets.Path path in paths)
            for (int i = 0; i + 1 < path.Line.Count; i++)
                if (SegmentDistance(x / 32, y / 32, path.Line[i], path.Line[i + 1]) < path.Width / 2 + margin / 32)
                    return false;
        double[] box = { x - margin, y - margin, x + margin, y - margin, x + margin, y + margin, x - margin, y + margin };
        foreach (Building b in buildings)
            if (Overlap(box, b.Extended)) return false;
        return true;
    }

    // The buildings of the playable town (for the props of the streets, see StreetProps.cs).
    public static List<Building> PlayableBuildings()
    {
        return buildings.FindAll(b => !b.IsBackdrop);
    }

    // Whether a prop may stand at (x, y) (map units) with radius round it: on land, off the island and the square, off the
    // streets (but up to their edge), and clear of every building but owner (the one it stands against; null for none).
    public static bool IsClearForProp(double x, double y, double radius, Building owner)
    {
        if (Terrain.DistanceToWater(x, y) < radius || Terrain.DistanceToIsland(x, y) < radius ||
            Terrain.DistanceToSquare(x, y) < radius)
            return false;
        foreach (Streets.Path path in paths)
            for (int i = 0; i + 1 < path.Line.Count; i++)
                if (SegmentDistance(x / 32, y / 32, path.Line[i], path.Line[i + 1]) < path.Width / 2 + radius / 32)
                    return false;
        double[] box = { x - radius, y - radius, x + radius, y - radius, x + radius, y + radius, x - radius, y + radius };
        foreach (Building b in buildings)
            if (b != owner && Overlap(box, b.Extended)) return false;
        return true;
    }

    // Whether (x, y) (map units) is on land, off the island and the square, and margin (map units) clear of every
    // building with all that sticks out of it: a lamppost by a street, which IsClear would refuse for being near it.
    public static bool IsClearOfBuildings(double x, double y, double margin)
    {
        if (Terrain.DistanceToWater(x, y) < margin || Terrain.DistanceToIsland(x, y) < margin ||
            Terrain.DistanceToSquare(x, y) < margin)
            return false;
        double[] box = { x - margin, y - margin, x + margin, y - margin, x + margin, y + margin, x - margin, y + margin };
        foreach (Building b in buildings)
            if (Overlap(box, b.Extended)) return false;
        return true;
    }

    // The fronts of the special buildings of the playable town of the given templates (the smithy, the warehouses...): the
    // middle of the front wall and the way it faces, { x, y, nx, ny } (map units, a unit direction).
    public static List<double[]> Fronts(string[] templates)
    {
        List<double[]> fronts = new List<double[]>();
        foreach (Building b in buildings)
        {
            if (b.IsBackdrop || !b.IsSpecial || Array.IndexOf(templates, b.Template) < 0) continue;
            double cx = 0, cy = 0;
            for (int i = 0; i < 8; i += 2) { cx += b.Core[i] / 4; cy += b.Core[i + 1] / 4; }
            double fx = (b.Core[0] + b.Core[2]) / 2, fy = (b.Core[1] + b.Core[3]) / 2;
            double length = Math.Sqrt((fx - cx) * (fx - cx) + (fy - cy) * (fy - cy));
            fronts.Add(new double[] { fx, fy, (fx - cx) / length, (fy - cy) / length });
        }
        return fronts;
    }

    // How far (x, y) (map units) is from the middle of the nearest building of the playable town (isBackdrop false) or of
    // the backdrop (true), in map units: the trees grow in the yards between the houses.
    public static double DistanceToBuildings(double x, double y, bool isBackdrop)
    {
        double nearest = double.MaxValue;
        foreach (Building b in buildings)
            if (b.IsBackdrop == isBackdrop)
                nearest = Math.Min(nearest, Distance(b, x / 32, y / 32) * 32);
        return nearest;
    }
}
