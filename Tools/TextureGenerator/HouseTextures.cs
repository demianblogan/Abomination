using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;

// The textures of the houses of the town (see Build/Plans/LevelExpansion.html, the nine templates A1..C3), drawn with
// code in the greenish-grey palette of the level (Wall_MossyBlocks, Floor_MossyFlagstone):
//   Wall_Logs        logs laid one on another, moss and mud in the gaps (A1, the log house)
//   Wall_HalfTimber  dark beams with plaster between them, the plaster fallen off here and there (B1, C1)
//   Wall_Daub        plaster on woven twigs, much of it fallen off (A3, the hut of daub)
//   Roof_Thatch      rotten straw in courses, moss on it (A1, A3)
//   Roof_Slate       grey slates with lichen (A2, B2, C2)
//   Window_House     a window of small leaded panes in a frame of wood, whole (every house)
//   Window_HouseCracked, Window_HouseBroken   the same with a few panes knocked out, and with most of them gone
//   Window_HouseLit  the whole window with a light inside: warm panes, and its _Emissive map, the glow of the panes
//   Shutter_Planks   a closed shutter of planks with a brace and iron hinges (every house)
//
// The walls and roofs are 128 x 128 and tile; one pixel is one map unit (3 cm), as Wall_MossyBlocks. The window and the
// shutter are pictures, 64 x 96, laid on at half a unit a pixel: 1 x 1.5 m.
//
// Written for the C# compiler built into Windows PowerShell (C# 5). Run it with GenerateHouses.ps1.
public static class HouseTextures
{
    // ---------- noise that tiles over a width x height picture ----------

    static uint Hash(int x, int y, int seed)
    {
        unchecked
        {
            uint h = (uint)(x * 374761393 + y * 668265263 + seed * 1442695041);
            h = (h ^ (h >> 13)) * 1274126177u;
            return h ^ (h >> 16);
        }
    }

    static double Rand(int x, int y, int seed) { return (Hash(x, y, seed) & 0xFFFFFF) / 16777216.0; }
    static int Wrap(int v, int p) { int r = v % p; return r < 0 ? r + p : r; }

    // Value noise on a lattice of cellsX x cellsY over the picture (width x height): random values at the points of the
    // lattice, blended smoothly between them; the lattice wraps, so the noise tiles.
    static double Value(double x, double y, int width, int height, int cellsX, int cellsY, int seed)
    {
        double fx = x * cellsX / width, fy = y * cellsY / height;
        int x0 = (int)Math.Floor(fx), y0 = (int)Math.Floor(fy);
        double tx = fx - x0, ty = fy - y0;
        tx = tx * tx * (3 - 2 * tx);
        ty = ty * ty * (3 - 2 * ty);
        double a = Rand(Wrap(x0, cellsX), Wrap(y0, cellsY), seed);
        double b = Rand(Wrap(x0 + 1, cellsX), Wrap(y0, cellsY), seed);
        double c = Rand(Wrap(x0, cellsX), Wrap(y0 + 1, cellsY), seed);
        double d = Rand(Wrap(x0 + 1, cellsX), Wrap(y0 + 1, cellsY), seed);
        double top = a + (b - a) * tx, bottom = c + (d - c) * tx;
        return top + (bottom - top) * ty;
    }

    // Several octaves of value noise, each with twice the cells and half the weight: big blotches with finer ones on them.
    static double Fbm(double x, double y, int width, int height, int cellsX, int cellsY, int octaves, int seed)
    {
        double sum = 0, amplitude = 1, total = 0;
        for (int i = 0; i < octaves; i++)
        {
            sum += Value(x, y, width, height, cellsX, cellsY, seed + i * 101) * amplitude;
            total += amplitude;
            amplitude *= 0.5;
            cellsX = Math.Min(cellsX * 2, width);
            cellsY = Math.Min(cellsY * 2, height);
        }
        return sum / total;
    }

    // How much moss (0..1) at (x, y): patches (cells of 8) where the patch noise is over threshold, broken into specks
    // by a fine noise, as the moss of Wall_MossyBlocks; a flat blend would look like paint.
    static double MossAt(int x, int y, int width, int height, double threshold, int seed)
    {
        double patch = Fbm(x, y, width, height, Math.Min(8, width / 8), Math.Min(8, height / 8), 3, seed);
        if (patch < threshold) return 0;
        double speck = Fbm(x, y, width, height, Math.Min(32, width / 4), Math.Min(32, height / 4), 2, seed + 50);
        double amount = (patch - threshold) * 6 + (speck - 0.55) * 2.5;
        return Math.Max(0, Math.Min(1, amount));
    }

    // Moss laid on a color: the darker moss at the edge of a patch, the lighter in its middle.
    static double[] WithMoss(double[] color, double moss)
    {
        if (moss <= 0) return color;
        return Mix(color, Mix(Moss, Olive, moss), Math.Min(0.85, moss * 1.4));
    }

    // ---------- colors ----------

    static double[] Hex(string h)
    {
        return new double[] { Convert.ToInt32(h.Substring(1, 2), 16) / 255.0, Convert.ToInt32(h.Substring(3, 2), 16) / 255.0,
                              Convert.ToInt32(h.Substring(5, 2), 16) / 255.0 };
    }

    static double[] Mix(double[] a, double[] b, double t)
    {
        t = Math.Max(0, Math.Min(1, t));
        return new double[] { a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t };
    }

    static double[] Mul(double[] a, double k) { return new double[] { a[0] * k, a[1] * k, a[2] * k }; }

    static Color ToColor(double[] c)
    {
        Func<double, int> channel = v => Math.Max(0, Math.Min(255, (int)Math.Round(v * 255)));
        return Color.FromArgb(channel(c[0]), channel(c[1]), channel(c[2]));
    }

    // The palette of the level (see Wall_MossyBlocks): silt in the gaps, moss and lichen, stone, rotten wood.
    static readonly double[] Silt = Hex("#23231A");
    static readonly double[] Moss = Hex("#4A4A2E");
    static readonly double[] Olive = Hex("#6B6A3C");
    static readonly double[] Lichen = Hex("#8F9450");
    static readonly double[] WetStone = Hex("#7D7458");
    static readonly double[] PaleStone = Hex("#9A927A");
    static readonly double[] Slate = Hex("#383B33");
    static readonly double[] SlateLight = Hex("#585B4C");
    static readonly double[] WoodDark = Hex("#2A211A");
    static readonly double[] WoodMid = Hex("#4E3E2C");
    static readonly double[] WoodGrey = Hex("#5E5644");
    static readonly double[] Plaster = Hex("#8A7F62");
    static readonly double[] PlasterDirty = Hex("#57533F");
    static readonly double[] Straw = Hex("#6E5F3A");
    static readonly double[] StrawDark = Hex("#3A3222");
    static readonly double[] Iron = Hex("#2E2D2A");
    static readonly double[] Glass = Hex("#1C2420");
    static readonly double[] GlassShine = Hex("#56664E");

    // ---------- the textures ----------

    // Logs: ten to the picture (40 cm each), round, so each is light along its middle and dark at its edges;
    // the grain of the bark runs along them; between them a dark gap of moss and mud. Every log is shifted along by its own
    // amount, so the grain and the knots do not line up.
    static Bitmap Logs(int seed)
    {
        const int W = 128, H = 128, Count = 10;
        Bitmap bitmap = new Bitmap(W, H);
        for (int y = 0; y < H; y++)
        {
            double row = y * Count / (double)H;
            int log = (int)Math.Floor(row);
            double across = row - log;                          // 0 at the top of the log, 1 at its bottom
            double shift = Rand(log, 0, seed) * W;
            double round = Math.Sin(across * Math.PI);          // 0 at the edges, 1 in the middle
            for (int x = 0; x < W; x++)
            {
                double u = Wrap((int)(x + shift), W);
                double grain = Fbm(u, y * 6.0, W, H * 6, 4, 48, 3, seed + 3);
                double[] wood = Mix(WoodMid, WoodGrey, 0.2 + 0.7 * grain);
                wood = Mul(wood, 0.25 + 0.95 * Math.Pow(round, 0.7));
                // The log above throws its shadow on the top of this one.
                if (across < 0.3) wood = Mul(wood, 0.6 + across * 1.3);

                // A knot now and then: a dark ring on the log.
                double knotX = Rand(log, 1, seed) * W, dx = Math.Abs(u - knotX), dy = (across - 0.5) * 10;
                dx = Math.Min(dx, W - dx);
                double knot = Math.Sqrt(dx * dx + dy * dy);
                if (Rand(log, 2, seed) < 0.6 && knot < 3.2) wood = Mix(wood, WoodDark, knot < 1.6 ? 0.9 : 0.5);

                // The gap between the logs: the top and the bottom pixel of every log, moss and mud, uneven.
                double gapNoise = Fbm(x, y, W, H, 16, 16, 2, seed + 7);
                bool isGap = across < 0.06 + 0.08 * gapNoise || across > 0.94 - 0.05 * gapNoise;
                double[] color = isGap ? Mix(Mul(Silt, 0.7), Moss, (gapNoise - 0.4) * 1.2) : wood;

                // Moss creeping out of the gaps, in patches.
                if (!isGap && round < 0.8) color = WithMoss(color, MossAt(x, y, W, H, 0.55, seed + 11));
                bitmap.SetPixel(x, y, ToColor(color));
            }
        }
        return bitmap;
    }

    // Plaster between dark beams: posts at the edges and in the middle (every 2 m), a rail at the top and the bottom of the
    // picture and one across at 1.5 m, a brace across one of the lower panels. The plaster is dirty, darker at the bottom,
    // cracked, and fallen off in patches, showing the woven twigs under it.
    static Bitmap HalfTimber(int seed)
    {
        const int W = 128, H = 128, Beam = 8;
        Bitmap bitmap = new Bitmap(W, H);
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++)
            {
                // Which beam the pixel is on, if any; and along which direction its grain runs.
                int px = x % 64;
                bool isPost = px < Beam / 2 || px >= 64 - Beam / 2;
                bool isRail = y < Beam / 2 || y >= H - Beam / 2 || (y >= 76 && y < 76 + Beam);
                // The brace: from the bottom of the left panel (x 4, y 124) to the rail (x 60, y 76), 8 wide.
                double t = (x - 4) / 56.0, braceY = 124 - 48 * t;
                bool isBrace = x < 64 && t >= 0 && t <= 1 && Math.Abs(y - braceY) < Beam * 0.65 && y >= 76;
                double[] color;
                if (isPost || isRail || isBrace)
                {
                    bool alongX = isRail && !isPost;
                    double grain = alongX ? Fbm(x, y * 8.0, W, H * 8, 4, 64, 3, seed + 5)
                                          : Fbm(x * 8.0, y, W * 8, H, 64, 4, 3, seed + 5);
                    color = Mix(WoodDark, WoodMid, grain * 1.2);
                    // The edges of a beam a little darker, as if rounded by the years.
                    bool isEdge = (isPost && (px == Beam / 2 - 1 || px == 64 - Beam / 2)) ||
                                  (alongX && (y == Beam / 2 - 1 || y == H - Beam / 2 || y == 76 || y == 76 + Beam - 1));
                    if (isEdge) color = Mul(color, 0.7);
                }
                else
                    color = Daub(x, y, W, H, seed, 0.66, 0.35 + 0.45 * y / H);
                bitmap.SetPixel(x, y, ToColor(color));
            }
        return bitmap;
    }

    // Daub: plaster on woven twigs, a hut of the poor; more of it fallen off than on a house of beams.
    static Bitmap DaubWall(int seed)
    {
        const int W = 128, H = 128;
        Bitmap bitmap = new Bitmap(W, H);
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++)
                bitmap.SetPixel(x, y, ToColor(Daub(x, y, W, H, seed, 0.58, 0.3 + 0.5 * y / H)));
        return bitmap;
    }

    // The color of plaster at (x, y): fallen off where the noise is above fallenAbove (lower: more fallen), dirt
    // (0..1) darkening it. Where it fell the woven twigs show: horizontal rods over and under vertical stakes, 8 apart.
    static double[] Daub(int x, int y, int width, int height, int seed, double fallenAbove, double dirt)
    {
        double patches = Fbm(x, y, width, height, 4, 4, 4, seed + 21);
        double grime = Fbm(x, y, width, height, 8, 8, 3, seed + 23);
        if (patches > fallenAbove)
        {
            // The twigs: rods 3 thick every 6 rows, stakes every 16 columns; a rod is dark where it goes behind a stake.
            bool isStake = Wrap(x, 16) < 3;
            int rodRow = Wrap(y, 6);
            double[] color = Silt;
            if (rodRow < 4)
            {
                bool behind = (Wrap(x / 16 + y / 6, 2) == 0) == isStake;
                double grain = Fbm(x * 4.0, y, width * 4, height, 32, 8, 2, seed + 25);
                color = Mix(WoodDark, WoodMid, grain);
                if (rodRow == 0 || rodRow == 3) color = Mul(color, 0.75);
                if (behind) color = Mul(color, 0.6);
            }
            else if (isStake) color = Mix(WoodDark, WoodMid, 0.4);
            // A dark rim where the plaster broke.
            return patches < fallenAbove + 0.025 ? Mix(color, Silt, 0.7) : color;
        }
        double[] plaster = Mix(Plaster, PlasterDirty, dirt * 0.8 + grime * 0.5);
        // The broken edge stands out a little: lighter, then the shadow of it below.
        if (patches > fallenAbove - 0.02) plaster = Mix(plaster, PaleStone, 0.4);
        // Streaks of dirt running down, and moss low on the wall.
        double streak = Fbm(x * 6.0, y * 0.5, width * 6, height, 48, 2, 2, seed + 27);
        if (streak > 0.62) plaster = Mix(plaster, PlasterDirty, (streak - 0.62) * 3);
        plaster = WithMoss(plaster, MossAt(x, y, width, height, 0.66 - 0.16 * y / height, seed + 29));
        // Thin cracks: where the fine noise crosses a narrow band.
        double crack = Fbm(x, y, width, height, 16, 16, 2, seed + 31);
        if (Math.Abs(crack - 0.5) < 0.008) plaster = Mul(plaster, 0.55);
        return plaster;
    }

    // Thatch: courses of straw 16 rows deep, each lapping over the one below; the straw runs down the roof, its ends dark
    // where the next course begins. Rotten, grey-brown, moss growing in it.
    static Bitmap Thatch(int seed)
    {
        const int W = 128, H = 128, Course = 16;
        Bitmap bitmap = new Bitmap(W, H);
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++)
            {
                int course = y / Course;
                double down = (y % Course) / (double)Course;          // 0 at the top of a course, 1 at its lower edge
                double strands = Fbm(x, y * 0.25 + course * 7, W, H, 64, 4, 3, seed + course);
                double[] color = Mix(StrawDark, Straw, (strands - 0.3) * 2.2);
                // The lower edge of a course is ragged (the ends of the straw) and throws a shadow on the next.
                double ragged = Rand(x, course, seed + 3) * 0.25;
                if (down > 0.8 - ragged) color = Mul(color, 0.85);
                if (down < 0.3) color = Mul(color, 0.35 + down * 2.2);
                color = WithMoss(color, MossAt(x, y, W, H, 0.6, seed + 41));
                bitmap.SetPixel(x, y, ToColor(color));
            }
        return bitmap;
    }

    // Slate: rows 16 deep, slates 14..22 wide, every row shifted half a slate; the lower edge of every slate is dark (the
    // shadow on the row below), some slates lighter or darker, a few cracked or missing (the black of the battens), lichen.
    static Bitmap SlateRoof(int seed)
    {
        const int W = 128, H = 128, Row = 16;
        // The joints of every row: slates of random width that fill the 128 exactly.
        int rows = H / Row;
        int[][] joints = new int[rows][];
        for (int r = 0; r < rows; r++)
        {
            System.Collections.Generic.List<int> list = new System.Collections.Generic.List<int>();
            int start = (r % 2) * 9, x = start;
            while (x < start + W)
            {
                list.Add(Wrap(x, W));
                x += 14 + (int)(Rand(r, x, seed) * 9);
            }
            if (start + W - x < 10 && list.Count > 1) list.RemoveAt(list.Count - 1);
            list.Sort();
            joints[r] = list.ToArray();
        }

        Bitmap bitmap = new Bitmap(W, H);
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++)
            {
                int r = y / Row, down = y % Row;
                int[] row = joints[r];
                int slate = row.Length - 1;
                for (int k = 0; k < row.Length; k++) if (row[k] <= x) slate = k;
                bool isJoint = Array.IndexOf(row, x) >= 0;

                double tone = Rand(slate, r, seed + 5);
                double grain = Fbm(x, y * 2.0, W, H * 2, 16, 32, 3, seed + 7);
                double[] color = Mix(Slate, SlateLight, tone * 0.7 + grain * 0.4);
                if (tone > 0.94) color = Mix(Silt, WoodDark, grain);            // a slate missing: the battens show
                if (down >= Row - 2) color = Mul(color, 0.45);                  // the lower edge and its shadow
                if (down == 0) color = Mul(color, 0.8);
                if (isJoint) color = Mul(color, 0.5);
                double lichen = MossAt(x, y, W, H, 0.63, seed + 9);
                if (lichen > 0) color = Mix(color, Mix(Olive, Lichen, lichen), Math.Min(1, lichen * 1.4));
                bitmap.SetPixel(x, y, ToColor(color));
            }
        return bitmap;
    }

    // A window of the town, 64 x 96 (1 x 1.5 m): a frame of dark wood 6 wide, a mullion and a transom of wood, and in
    // each of the four lights small diamond panes of dark glass in lead; a dull green shine on the upper panes.
    // damage says how broken it is: 0 whole, 1 two small holes (a few panes knocked out), 2 four big holes, most of the
    // panes gone. A pane is gone (black) when its middle lies in a hole; the holes are round, their edges ragged by the
    // random of the pane.
    static Bitmap Window(int seed, int damage) { return Window(seed, damage, null, null); }

    // The roughness of a window (its _MetalRough map: roughness in green, no metal), drawn with it: the glass smooth, so
    // it mirrors the street and the sky (the reflection probes, the reflections of the screen), every pane a little
    // differently tilted in its lead as old glass is; the lead and the wood rough; a hole matte black.
    const double GlassRoughness = 0.06, LeadRoughness = 0.5, WoodRoughness = 0.8;

    static Color RoughnessColor(double roughness)
    {
        int green = (int)Math.Round(Math.Max(0, Math.Min(1, roughness)) * 255);
        return Color.FromArgb(255, 255, green, 0);
    }

    // The panes of a lit window (Window_HouseLit) glow from a candle or a hearth inside, low in the middle of the room: a
    // pane is the brighter the nearer it is to (32, 74), and each a little different, as old glass is. The color map has
    // the warm panes; glow, if given, gets the emission: the same warm color on the panes, black on the wood and lead.
    static readonly double[] LitDim = Hex("#4A2A0E");
    static readonly double[] LitBright = Hex("#E0A050");

    static Bitmap Window(int seed, int damage, Bitmap glow, Bitmap roughnessMap)
    {
        Random random = new Random(seed + 77);
        int holeCount = damage == 0 ? 0 : damage == 1 ? 2 : 4;
        double[][] holes = new double[holeCount][];
        for (int i = 0; i < holeCount; i++)
            holes[i] = new double[] { 10 + random.NextDouble() * 44, 10 + random.NextDouble() * 76,
                                      damage == 1 ? 5 + random.NextDouble() * 4 : 12 + random.NextDouble() * 8 };

        const int W = 64, H = 96, Frame = 6, Bar = 4;
        Bitmap bitmap = new Bitmap(W, H);
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++)
            {
                bool isFrame = x < Frame || x >= W - Frame || y < Frame || y >= H - Frame;
                bool isMullion = Math.Abs(x - W / 2 + 0.5) < Bar / 2;
                bool isTransom = Math.Abs(y - 36 + 0.5) < Bar / 2;
                double[] color;
                double roughness = WoodRoughness;
                if (isFrame || isMullion || isTransom)
                {
                    double grain = isFrame && (x < Frame || x >= W - Frame) || isMullion
                        ? Fbm(x * 8.0, y, W * 8, H, 64, 6, 2, seed) : Fbm(x, y * 8.0, W, H * 8, 4, 64, 2, seed);
                    color = Mix(WoodDark, WoodMid, grain);
                    // The inner edge of the frame in shadow.
                    if (x == Frame - 1 || x == W - Frame || y == Frame - 1 || y == H - Frame) color = Mul(color, 0.6);
                }
                else
                {
                    // Diamonds: lead along the lines x + y and x - y every 8 pixels.
                    bool isLead = Wrap(x + y, 8) == 0 || Wrap(x - y, 8) == 0;
                    int diamondA = (int)Math.Floor((x + y) / 8.0), diamondB = (int)Math.Floor((x - y) / 8.0);
                    double shine = Math.Max(0, 1 - y / 40.0) * 0.5 + Rand(diamondA, diamondB, seed + 3) * 0.25;
                    color = Mix(Glass, GlassShine, shine);
                    if (glow != null)
                    {
                        double near = Math.Sqrt((x - 32) * (x - 32) + (y - 74) * (y - 74) * 0.6);
                        double light = Math.Max(0.15, 1 - near / 60.0) * (0.75 + 0.25 * Rand(diamondA, diamondB, seed + 7));
                        color = Mix(LitDim, LitBright, light);
                        if (!isLead) glow.SetPixel(x, y, ToColor(Mul(color, 0.9)));
                    }
                    // The middle of the pane: where its two diagonals cross.
                    double middleX = (diamondA + diamondB + 1) * 4.0, middleY = (diamondA - diamondB) * 4.0;
                    bool isGone = false, isLeadGone = false;
                    foreach (double[] hole in holes)
                    {
                        double dx = middleX - hole[0], dy = middleY - hole[1];
                        if (Math.Sqrt(dx * dx + dy * dy) < hole[2] * (0.75 + 0.5 * Rand(diamondA, diamondB, seed + 5)))
                            isGone = true;
                        // The lead too is torn out in the middle of a hole; at its edge it still hangs.
                        double px = x - hole[0], py = y - hole[1];
                        if (Math.Sqrt(px * px + py * py) < hole[2] * 0.7) isLeadGone = true;
                    }
                    roughness = GlassRoughness + 0.06 * Rand(diamondA, diamondB, seed + 11);
                    if (isGone) { color = Hex("#080A08"); roughness = 1.0; }
                    if (isLead && !isLeadGone) { color = Iron; roughness = LeadRoughness; }
                }
                bitmap.SetPixel(x, y, ToColor(color));
                if (roughnessMap != null) roughnessMap.SetPixel(x, y, RoughnessColor(roughness));
            }
        return bitmap;
    }

    // A closed shutter, 64 x 96: four upright planks, two ledges across and a brace between them (a Z), iron hinges
    // reaching across from the left; the wood grey and rotten, moss at the bottom.
    static Bitmap Shutter(int seed)
    {
        const int W = 64, H = 96;
        Bitmap bitmap = new Bitmap(W, H);
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++)
            {
                int plank = x / 16;
                bool isLedge = (y >= 10 && y < 20) || (y >= 76 && y < 86);
                double t = (y - 20) / 56.0, braceX = 6 + 52 * t;
                bool isBrace = t >= 0 && t <= 1 && Math.Abs(x - braceX) < 6;
                double[] color;
                if (isLedge || isBrace)
                {
                    double grain = isLedge ? Fbm(x, y * 8.0, W, H * 8, 4, 64, 2, seed + 3)
                                           : Fbm(x * 4.0, y * 4.0, W * 4, H * 4, 16, 16, 2, seed + 3);
                    color = Mix(WoodDark, WoodGrey, grain * 0.9);
                    if (y == 19 || y == 85 || (isBrace && Math.Abs(x - braceX) > 5)) color = Mul(color, 0.55);
                }
                else
                {
                    double grain = Fbm(x * 8.0 + plank * 13, y, W * 8, H, 64, 6, 3, seed + plank);
                    color = Mix(WoodDark, WoodGrey, 0.2 + grain * 0.8 + (Rand(plank, 0, seed) - 0.5) * 0.25);
                    if (x % 16 == 0) color = Mul(color, 0.4);                     // the gap between planks
                }
                // Hinges: iron straps across the ledges from the left, to x 40, with a round end.
                bool isHinge = ((y >= 12 && y < 18) || (y >= 78 && y < 84)) && x < 40;
                if (isHinge) color = Mix(Iron, Hex("#5A3420"), Fbm(x, y, W, H, 16, 16, 2, seed + 9) * 0.8);
                if (isHinge && (x == 6 || x == 34) && (y == 14 || y == 80)) color = Hex("#141210");  // nails
                color = WithMoss(color, MossAt(x, y, W, H, 0.78 - 0.2 * y / H, seed + 11));
                bitmap.SetPixel(x, y, ToColor(color));
            }
        return bitmap;
    }

    // ---------- the run ----------

    // Only the lit window and its glow (Window_HouseLit, Window_HouseLit_Emissive): the same window as Window_House.
    public static void RunLitWindow(string episode1Directory)
    {
        Bitmap glow = new Bitmap(64, 96);
        using (Graphics g = Graphics.FromImage(glow)) g.Clear(Color.Black);
        Bitmap roughness = new Bitmap(64, 96);
        Window(1601, 0, glow, roughness).Save(Path.Combine(episode1Directory, "Window_HouseLit.png"), ImageFormat.Png);
        roughness.Save(Path.Combine(episode1Directory, "Window_HouseLit_MetalRough.png"), ImageFormat.Png);
        glow.Save(Path.Combine(episode1Directory, "Window_HouseLit_Emissive.png"), ImageFormat.Png);
    }

    public static void Run(string episode1Directory)
    {
        Directory.CreateDirectory(episode1Directory);
        string[] names = { "Wall_Logs", "Wall_HalfTimber", "Wall_Daub", "Roof_Thatch", "Roof_Slate", "Window_House",
                           "Window_HouseCracked", "Window_HouseBroken", "Shutter_Planks" };
        Bitmap[] textures = { Logs(1101), HalfTimber(1201), DaubWall(1301), Thatch(1401), SlateRoof(1501), Window(1601, 0),
                              Window(1611, 1), Window(1621, 2), Shutter(1701) };
        for (int i = 0; i < names.Length; i++)
            textures[i].Save(Path.Combine(episode1Directory, names[i] + ".png"), ImageFormat.Png);

        // The roughness of the three windows, drawn again with them (the same seeds give the same windows).
        string[] windows = { "Window_House", "Window_HouseCracked", "Window_HouseBroken" };
        int[][] windowSeeds = { new[] { 1601, 0 }, new[] { 1611, 1 }, new[] { 1621, 2 } };
        for (int i = 0; i < windows.Length; i++)
        {
            Bitmap roughness = new Bitmap(64, 96);
            Window(windowSeeds[i][0], windowSeeds[i][1], null, roughness);
            roughness.Save(Path.Combine(episode1Directory, windows[i] + "_MetalRough.png"), ImageFormat.Png);
        }
    }
}
