using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;

// The tufts of grass and weeds of the level (see World::BuildGrassMesh): four kinds side by side in one texture, each a
// square of 32 x 32 texels, its roots on the bottom edge. A tuft takes one of the squares at random, so the ground is
// not covered by copies of one picture.
//   0 dry grass        tall thin blades of straw and khaki, leaning
//   1 tussock          a low dense fan of short blades, grey-green and khaki
//   2 seed heads       a few tall stalks with ears of seed at their tips over short blades
//   3 weeds            broad leaves of burdock and plantain growing out of the root, dark green-brown, low
// Every texel fully opaque or fully transparent (the level throws the transparent ones away, Lit.frag); a column of
// empty texels at both sides of every square, so the smaller copies of the texture do not mix the squares. The blades
// are two texels wide at their root and never thinner than one: a texel is about 2 cm on a tuft of half a meter, the
// width of a real blade, and a thinner one shimmered from afar. Written for the C# compiler of Windows PowerShell (C# 5).
public static class GrassTextures
{
    public const int Cell = 32;
    public const int KindCount = 4;

    // The colors of a blade from its root to its tip (sRGB), in the colors of Floor_DeadGrass and the moss of the walls.
    static readonly int[][] Straw = { new[] { 44, 36, 20 }, new[] { 104, 86, 48 } };
    static readonly int[][] Khaki = { new[] { 40, 34, 22 }, new[] { 88, 76, 44 } };
    static readonly int[][] Bleached = { new[] { 50, 40, 24 }, new[] { 122, 100, 60 } };
    static readonly int[][] GreyGreen = { new[] { 36, 38, 26 }, new[] { 80, 84, 56 } };
    static readonly int[][] DarkLeaf = { new[] { 34, 38, 24 }, new[] { 66, 72, 42 } };

    // ---------- drawing on one square ----------

    // A square of the texture: its colors (Color.Empty where nothing is drawn), the roots at the bottom (y = Cell - 1).
    class Square
    {
        public Color[,] Texels = new Color[Cell, Cell];

        public void Set(int x, int y, double[] color)
        {
            // Inside the square, but never in its first and last column (the empty border).
            if (x < 1 || x > Cell - 2 || y < 0 || y > Cell - 1)
                return;
            Texels[x, y] = Color.FromArgb(255, Clamp(color[0]), Clamp(color[1]), Clamp(color[2]));
        }
    }

    static int Clamp(double value) { return Math.Max(0, Math.Min(255, (int)Math.Round(value))); }

    static double[] Mix(int[][] colors, double t)
    {
        t = Math.Min(1.0, t);
        return new[] { colors[0][0] + (colors[1][0] - colors[0][0]) * t, colors[0][1] + (colors[1][1] - colors[0][1]) * t,
                       colors[0][2] + (colors[1][2] - colors[0][2]) * t };
    }

    // One blade from the root up: a curve that leans more and more towards its tip (a parabola), rootWidth texels wide
    // for its lower part and one texel near its tip, darker at the root.
    static void DrawBlade(Square square, Random random, double rootX, double height, double lean, int[][] colors,
                          int rootWidth)
    {
        int steps = (int)(height * 3);
        for (int step = 0; step <= steps; step++)
        {
            double t = (double)step / steps;
            double x = rootX + lean * t * t;
            double y = Cell - 1 - t * height;
            int width = t < 0.4 ? rootWidth : 1;
            // Lighter towards the tip, and a little uneven along the blade (a texel lighter or darker by up to 8).
            double[] color = Mix(colors, t * 1.2);
            double speck = (random.NextDouble() - 0.5) * 16;
            color = new[] { color[0] + speck, color[1] + speck, color[2] + speck * 0.7 };
            for (int dx = 0; dx < width; dx++)
                square.Set((int)Math.Floor(x) + dx, (int)Math.Floor(y), color);
        }
    }

    static int[][] Pick(Random random, params int[][][] choices) { return choices[random.Next(choices.Length)]; }

    static Square DrawDryGrass(Random random)
    {
        Square square = new Square();
        for (int i = 0; i < 12; i++)
        {
            double height = (0.45 + 0.52 * random.NextDouble()) * Cell;
            DrawBlade(square, random, 6 + random.NextDouble() * (Cell - 12), height, (random.NextDouble() - 0.5) * 0.8 * height,
                      Pick(random, Straw, Khaki, Bleached), 2);
        }
        return square;
    }

    static Square DrawTussock(Random random)
    {
        Square square = new Square();
        for (int i = 0; i < 16; i++)
        {
            double height = (0.28 + 0.3 * random.NextDouble()) * Cell;
            double rootX = Cell / 2.0 - 5 + random.NextDouble() * 10;
            // Fanned out: the blades on the left lean left, those on the right right.
            double lean = ((rootX - Cell / 2.0) / 5.0 * 0.6 + (random.NextDouble() - 0.5) * 0.4) * height;
            DrawBlade(square, random, rootX, height, lean, Pick(random, GreyGreen, GreyGreen, Khaki), 2);
        }
        return square;
    }

    static Square DrawSeedHeads(Random random)
    {
        Square square = new Square();
        for (int i = 0; i < 6; i++)
        {
            double height = (0.25 + 0.2 * random.NextDouble()) * Cell;
            DrawBlade(square, random, 6 + random.NextDouble() * (Cell - 12), height, (random.NextDouble() - 0.5) * 0.7 * height,
                      Pick(random, Khaki, GreyGreen), 2);
        }
        for (int i = 0; i < 4; i++)
        {
            double height = (0.72 + 0.26 * random.NextDouble()) * Cell;
            double rootX = 8 + random.NextDouble() * (Cell - 16);
            double lean = (random.NextDouble() - 0.5) * 0.3 * height;
            DrawBlade(square, random, rootX, height, lean, Straw, 1);
            // The ear: a spindle of pale seed 3 texels wide and 7 high at the tip (narrower at its ends), its grains
            // light and dark in turn, lit from one side.
            int tipX = (int)Math.Floor(rootX + lean);
            int tipY = (int)Math.Floor(Cell - 1 - height);
            for (int dy = 0; dy < 7; dy++)
            {
                int halfWidth = dy == 0 || dy == 6 ? 0 : 1;
                for (int dx = -halfWidth; dx <= halfWidth; dx++)
                {
                    double shade = (dx < 0 ? 1.0 : dx == 0 ? 0.9 : 0.72) * ((dy + dx) % 2 == 0 ? 1.0 : 0.86);
                    square.Set(tipX + dx, tipY + dy, new[] { 150 * shade, 126 * shade, 76 * shade });
                }
            }
        }
        return square;
    }

    static Square DrawWeeds(Random random)
    {
        Square square = new Square();
        // Broad leaves from the root, each a long ellipse turned by its angle, with a darker vein along its middle.
        int leafCount = 8;
        for (int i = 0; i < leafCount; i++)
        {
            // From the right to the left; the middle ones stand up higher and longer.
            double angle = Math.PI * (0.1 + 0.8 * (i + random.NextDouble() * 0.6) / leafCount);
            double length = 11 + random.NextDouble() * 5 + 6 * Math.Sin(angle);
            double width = 3.0 + random.NextDouble() * 1.5;
            double rootX = Cell / 2.0 + (random.NextDouble() - 0.5) * 4;
            double ax = Math.Cos(angle), ay = -Math.Sin(angle);
            for (int y = 0; y < Cell; y++)
                for (int x = 0; x < Cell; x++)
                {
                    // The texel in the axes of the leaf: along it from the root (0..length), across it.
                    double px = x + 0.5 - rootX, py = y + 0.5 - (Cell - 1);
                    double along = px * ax + py * ay;
                    double across = -px * ay + py * ax;
                    if (along < 0 || along > length)
                        continue;
                    // Narrow at the stalk, widest past the middle, pointed at the tip.
                    double t = along / length;
                    double halfWidth = width * Math.Sin(Math.PI * Math.Pow(t, 0.8));
                    if (t < 0.15)
                        halfWidth = 0.6;
                    if (Math.Abs(across) > halfWidth)
                        continue;
                    double[] color = Mix(DarkLeaf, 0.3 + t * 0.8);
                    if (Math.Abs(across) < 0.5 && t > 0.15)
                        color = new[] { color[0] * 0.75, color[1] * 0.75, color[2] * 0.75 };
                    square.Set(x, y, color);
                }
        }
        // A thin stalk with a few dry seeds, standing over the leaves.
        double stalkHeight = (0.6 + 0.2 * random.NextDouble()) * Cell;
        DrawBlade(square, random, Cell / 2.0 + 2, stalkHeight, 2, Khaki, 1);
        return square;
    }

    // ---------- the texture ----------

    public static Bitmap MakeTexture()
    {
        Random random = new Random(29);
        Square[] squares = { DrawDryGrass(random), DrawTussock(random), DrawSeedHeads(random), DrawWeeds(random) };
        Bitmap bitmap = new Bitmap(Cell * KindCount, Cell, PixelFormat.Format32bppArgb);
        for (int kind = 0; kind < KindCount; kind++)
            for (int y = 0; y < Cell; y++)
                for (int x = 0; x < Cell; x++)
                    bitmap.SetPixel(kind * Cell + x, y, squares[kind].Texels[x, y].A == 0 ? Color.FromArgb(0, 0, 0, 0)
                                                                                         : squares[kind].Texels[x, y]);
        return bitmap;
    }

    public static void Run(string textureDirectory)
    {
        MakeTexture().Save(Path.Combine(textureDirectory, "Grass_Tufts.png"), ImageFormat.Png);
    }

    // ---------- the leaves of the bushes ----------

    // A clump of leaves for the overgrown bushes (Tools/Blender/MakeBushes.py): 64 x 64, small leaves on twigs spreading
    // from the middle every way, a ragged round clump; transparent around. Most leaves dark
    // grey-green, some dry and brown; a leaf lighter on its upper half, as lit from above. A card of the bush is about
    // half a meter, so a texel is a centimeter and a leaf 4 to 6 of them.
    static readonly int[][] LeafColors = { new[] { 46, 54, 32 }, new[] { 58, 66, 38 }, new[] { 38, 44, 28 },
                                           new[] { 66, 72, 42 }, new[] { 84, 70, 40 } };

    public static Bitmap MakeLeaves()
    {
        const int Size = 64;
        Random random = new Random(53);
        Color[,] texels = new Color[Size, Size];
        // The twigs: lines from the middle out to the edge of the clump, the leaves along them.
        const int TwigCount = 11;
        for (int twig = 0; twig < TwigCount; twig++)
        {
            double angle = 2 * Math.PI * (twig + random.NextDouble() * 0.7) / TwigCount;
            double length = 18 + random.NextDouble() * 9;
            double startX = Size / 2.0 + (random.NextDouble() - 0.5) * 4, startY = Size / 2.0 + (random.NextDouble() - 0.5) * 4;
            for (int step = 0; step <= (int)length; step++)
            {
                double x = startX + Math.Cos(angle) * step, y = startY - Math.Sin(angle) * step;
                int ix = (int)x, iy = (int)y;
                if (ix >= 1 && ix < Size - 1 && iy >= 0 && iy < Size && step < length * 0.8)
                    texels[ix, iy] = Color.FromArgb(255, 44, 36, 26);
                // A leaf every few texels along the twig, on alternate sides, pointing outward.
                if (step > 2 && step % 3 == 0)
                {
                    double side = (step / 3) % 2 == 0 ? 1 : -1;
                    double leafAngle = angle + side * (0.6 + random.NextDouble() * 0.5);
                    double leafLength = 4 + random.NextDouble() * 2.5, leafWidth = 1.4 + random.NextDouble() * 0.8;
                    int[] baseColor = LeafColors[random.Next(random.NextDouble() < 0.15 ? LeafColors.Length : 4)];
                    double ax = Math.Cos(leafAngle), ay = -Math.Sin(leafAngle);
                    for (int py = -8; py <= 8; py++)
                        for (int px = -8; px <= 8; px++)
                        {
                            double along = px * ax + py * ay, across = -px * ay + py * ax;
                            if (along < 0 || along > leafLength)
                                continue;
                            double halfWidth = leafWidth * Math.Sin(Math.PI * along / leafLength) + 0.3;
                            if (Math.Abs(across) > halfWidth)
                                continue;
                            int tx = ix + px, ty = iy + py;
                            if (tx < 1 || tx > Size - 2 || ty < 0 || ty >= Size)
                                continue;
                            // Lighter on the half that faces up, darker below; a little uneven.
                            double shade = (across * ay < 0 ? 1.12 : 0.88) + (random.NextDouble() - 0.5) * 0.1;
                            texels[tx, ty] = Color.FromArgb(255, Clamp(baseColor[0] * shade), Clamp(baseColor[1] * shade),
                                                            Clamp(baseColor[2] * shade));
                        }
                }
            }
        }
        Bitmap bitmap = new Bitmap(Size, Size, PixelFormat.Format32bppArgb);
        for (int y = 0; y < Size; y++)
            for (int x = 0; x < Size; x++)
                bitmap.SetPixel(x, y, texels[x, y].A == 0 ? Color.FromArgb(0, 0, 0, 0) : texels[x, y]);
        return bitmap;
    }

    public static void RunLeaves(string textureDirectory, string previewPath)
    {
        Bitmap leaves = MakeLeaves();
        leaves.Save(Path.Combine(textureDirectory, "Leaves_Bush.png"), ImageFormat.Png);
        Bitmap preview = new Bitmap(leaves.Width * 8, leaves.Height * 8);
        using (Graphics g = Graphics.FromImage(preview))
        {
            g.Clear(Color.FromArgb(24, 26, 22));
            g.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.NearestNeighbor;
            g.PixelOffsetMode = System.Drawing.Drawing2D.PixelOffsetMode.Half;
            g.DrawImage(leaves, new Rectangle(0, 0, preview.Width, preview.Height));
        }
        preview.Save(previewPath, ImageFormat.Png);
    }

    // A sheet to judge them: every kind 8 times larger over the dead grass and the earth of the level, drawn without
    // smoothing as the game draws them.
    public static void RunPreview(string groundDirectory, string previewPath)
    {
        string[] grounds = { "Floor_DeadGrass", "Floor_GraveEarth" };
        const int Scale = 8, Size = Cell * Scale, Gap = 8;
        Bitmap texture = MakeTexture();
        Bitmap sheet = new Bitmap((Size + Gap) * KindCount + Gap, (Size + Gap) * grounds.Length + Gap);
        using (Graphics g = Graphics.FromImage(sheet))
        {
            g.Clear(Color.FromArgb(24, 26, 22));
            g.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.NearestNeighbor;
            g.PixelOffsetMode = System.Drawing.Drawing2D.PixelOffsetMode.Half;
            for (int row = 0; row < grounds.Length; row++)
                using (Bitmap ground = new Bitmap(Path.Combine(groundDirectory, grounds[row] + ".png")))
                    for (int kind = 0; kind < KindCount; kind++)
                    {
                        int left = Gap + kind * (Size + Gap), top = Gap + row * (Size + Gap);
                        g.SetClip(new Rectangle(left, top, Size, Size));
                        for (int ty = 0; ty < Cell; ty += ground.Height / 2)
                            for (int tx = 0; tx < Cell; tx += ground.Width / 2)
                                g.DrawImage(ground, new Rectangle(left + tx * Scale, top + ty * Scale,
                                                                  ground.Width * Scale / 2, ground.Height * Scale / 2));
                        g.DrawImage(texture, new Rectangle(left, top, Size, Size),
                                    new Rectangle(kind * Cell, 0, Cell, Cell), GraphicsUnit.Pixel);
                        g.ResetClip();
                    }
        }
        sheet.Save(previewPath, ImageFormat.Png);
    }
}
