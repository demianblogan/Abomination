using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;

// The leaves and the litter the wind blows over the ground (see Gameplay::WindLitter): eight kinds side by side, each a
// square of 16 x 16 texels, a texel under a centimeter. Dry and dead, in the browns and khakis of Floor_DeadGrass.
//   0-2 leaves with a smooth edge: broad, narrow, small        3 a leaf with pointed lobes (maple)
//   4 a leaf with round lobes (oak)   5 a torn leaf            6 a twig              7 stalks of straw
// Every texel fully opaque or fully transparent. Written for the C# compiler of Windows PowerShell (C# 5).
public static class LeafTextures
{
    const int Cell = 16;
    const int KindCount = 8;

    // The colors of the kinds (sRGB): dead browns, one rusty, one khaki, one nearly black.
    static readonly int[][] Colors = {
        new[] { 106, 78, 42 }, new[] { 92, 82, 48 }, new[] { 118, 90, 50 }, new[] { 92, 56, 36 },
        new[] { 88, 64, 36 }, new[] { 74, 58, 38 }, new[] { 62, 48, 34 }, new[] { 128, 108, 66 } };

    static int Clamp(double value) { return Math.Max(0, Math.Min(255, (int)Math.Round(value))); }

    static void Set(Color[,] texels, int x, int y, int[] color, double shade)
    {
        // An empty border, so the smaller copies of the texture do not mix the squares.
        if (x < 1 || x > Cell - 2 || y < 1 || y > Cell - 2)
            return;
        texels[x, y] = Color.FromArgb(255, Clamp(color[0] * shade), Clamp(color[1] * shade), Clamp(color[2] * shade));
    }

    // How far a leaf of a kind reaches to the side (texels) at t of its length (0 the stalk, 1 the tip).
    static double GetHalfWidth(int kind, double t)
    {
        double oval = Math.Sin(Math.PI * Math.Pow(t, 0.8));
        switch (kind)
        {
            case 0: return 4.6 * oval;
            case 1: return 2.6 * oval;
            case 2: return 3.2 * oval;
            // Pointed lobes: teeth that rise slowly and fall at once.
            case 3: return oval * (2.0 + 4.6 * ((t * 3.0) % 1.0));
            // Round lobes: a wave.
            case 4: return oval * (3.4 + 1.7 * Math.Sin(t * Math.PI * 6));
            default: return 4.2 * oval;
        }
    }

    static Color[,] MakeLeaf(int kind)
    {
        Color[,] texels = new Color[Cell, Cell];
        Random random = new Random(17 + kind * 31);
        double length = kind == 2 ? 8.5 : 12.5;

        // From the lower left corner to the upper right one.
        double startX = 7.5 - length * 0.36, startY = 7.5 + length * 0.36, ax = Math.Sqrt(0.5), ay = -Math.Sqrt(0.5);
        for (int y = 0; y < Cell; y++)
            for (int x = 0; x < Cell; x++)
            {
                double px = x - startX, py = y - startY;
                double along = px * ax + py * ay, across = -px * ay + py * ax;
                double t = along / length;
                bool isStalk = along > -3 && along <= 0.5 && Math.Abs(across) < 0.6;
                if (isStalk)
                {
                    Set(texels, x, y, Colors[kind], 0.6);
                    continue;
                }
                if (t <= 0 || t >= 1 || Math.Abs(across) > GetHalfWidth(kind, t))
                    continue;
                // The torn leaf: a bite out of one side.
                if (kind == 5 && across > 0.6 && t > 0.35 && t < 0.8)
                    continue;

                // One half lighter than the other, as if folded a little; the vein in the middle dark; the edge browner;
                // spots of rot.
                double shade = across < 0 ? 1.15 : 0.88;
                if (Math.Abs(across) < 0.55)
                    shade = 0.62;
                else if (Math.Abs(across) > GetHalfWidth(kind, t) - 0.9)
                    shade *= 0.82;
                if (random.NextDouble() < 0.1)
                    shade *= 0.7;
                Set(texels, x, y, Colors[kind], shade + (random.NextDouble() - 0.5) * 0.1);
            }
        return texels;
    }

    static void DrawLine(Color[,] texels, double x0, double y0, double x1, double y1, int[] color, double shade)
    {
        int steps = (int)(Math.Max(Math.Abs(x1 - x0), Math.Abs(y1 - y0)) * 2);
        for (int step = 0; step <= steps; step++)
        {
            double t = (double)step / steps;
            Set(texels, (int)Math.Round(x0 + (x1 - x0) * t), (int)Math.Round(y0 + (y1 - y0) * t), color,
                shade * (step % 5 == 0 ? 0.75 : 1.0));
        }
    }

    static Color[,] MakeKind(int kind)
    {
        if (kind < 6)
            return MakeLeaf(kind);
        Color[,] texels = new Color[Cell, Cell];
        if (kind == 6)
        {
            // A twig with two side shoots, two texels thick at its foot.
            DrawLine(texels, 2, 13, 13, 3, Colors[6], 1.0);
            DrawLine(texels, 2, 12, 7, 8, Colors[6], 1.3);
            DrawLine(texels, 6, 9, 6, 4, Colors[6], 0.9);
            DrawLine(texels, 9, 6, 13, 7, Colors[6], 1.1);
        }
        else
        {
            // Three stalks of straw crossing, one bent.
            DrawLine(texels, 1, 11, 14, 5, Colors[7], 1.0);
            DrawLine(texels, 3, 5, 12, 12, Colors[7], 0.8);
            DrawLine(texels, 4, 13, 8, 7, Colors[7], 1.15);
            DrawLine(texels, 8, 7, 13, 8, Colors[7], 1.05);
        }
        return texels;
    }

    static Bitmap MakeTexture()
    {
        Bitmap bitmap = new Bitmap(Cell * KindCount, Cell, PixelFormat.Format32bppArgb);
        for (int kind = 0; kind < KindCount; kind++)
        {
            Color[,] texels = MakeKind(kind);
            for (int y = 0; y < Cell; y++)
                for (int x = 0; x < Cell; x++)
                    // The empty texels brown too: the edges of a leaf seen from afar do not get dark.
                    bitmap.SetPixel(kind * Cell + x, y, texels[x, y].A == 0
                        ? Color.FromArgb(0, Colors[kind][0], Colors[kind][1], Colors[kind][2]) : texels[x, y]);
        }
        return bitmap;
    }

    public static void Run(string effectsDirectory)
    {
        using (Bitmap texture = MakeTexture())
            texture.Save(Path.Combine(effectsDirectory, "Leaves.png"), ImageFormat.Png);
    }

    // A sheet to judge them: every kind 8 times larger over the grounds of the level, and below as big as in the game
    // (a few scattered), drawn without smoothing as the game draws them.
    public static void RunPreview(string groundDirectory, string previewPath)
    {
        string[] grounds = { "Floor_DeadGrass", "Floor_Cobblestones", "Floor_MossyFlagstone" };
        const int Scale = 9, Size = Cell * Scale;
        using (Bitmap texture = MakeTexture())
        using (Bitmap sheet = new Bitmap(Size * KindCount, Size * (grounds.Length + 2)))
        using (Graphics g = Graphics.FromImage(sheet))
        {
            g.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.NearestNeighbor;
            g.PixelOffsetMode = System.Drawing.Drawing2D.PixelOffsetMode.Half;
            Random random = new Random(5);
            for (int row = 0; row < grounds.Length; row++)
                using (Bitmap ground = new Bitmap(Path.Combine(groundDirectory, grounds[row] + ".png")))
                {
                    bool isScatter = row == grounds.Length - 1;
                    int top = row * Size, height = isScatter ? Size * 3 : Size;
                    g.SetClip(new Rectangle(0, top, sheet.Width, height));
                    // A texel of the ground is 3 cm, of a leaf 0.8 cm: about 4 to 1 in the scattered picture.
                    int tile = isScatter ? ground.Width * 6 : ground.Width * 9;
                    for (int y = top; y < top + height; y += tile)
                        for (int x = 0; x < sheet.Width; x += tile)
                            g.DrawImage(ground, new Rectangle(x, y, tile, tile));
                    for (int index = 0; index < (isScatter ? 60 : KindCount); index++)
                    {
                        Rectangle source = new Rectangle(index % KindCount * Cell, 0, Cell, Cell);
                        if (!isScatter)
                        {
                            g.DrawImage(texture, new Rectangle(index * Size, top, Size, Size), source, GraphicsUnit.Pixel);
                            continue;
                        }
                        g.TranslateTransform(random.Next(sheet.Width), top + random.Next(height));
                        g.RotateTransform(random.Next(360));
                        g.DrawImage(texture, new Rectangle(-14, -14, 28, 28), source, GraphicsUnit.Pixel);
                        g.ResetTransform();
                    }
                    g.ResetClip();
                }
            sheet.Save(previewPath, ImageFormat.Png);
        }
    }
}
