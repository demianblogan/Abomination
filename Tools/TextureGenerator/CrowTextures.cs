using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;

// The parts of the crows flying far over the trees (see Gameplay::Crows), three squares of 32 x 32 texels side by side, a
// texel about 1.6 cm:
//   0 the body from above, the beak at the top   1 the body from its side, the beak to the right
//   2 the right wing from above: its root at the left edge, its front edge at the top; the game bends it in the middle
// Nearly black, with the grey-blue shine of feathers. Every texel fully opaque or fully transparent. Written for the C#
// compiler of Windows PowerShell (C# 5).
public static class CrowTextures
{
    const int Cell = 32;
    const int PartCount = 3;

    static readonly int[] Feather = { 30, 31, 35 };
    static readonly int[] Shine = { 52, 56, 66 };
    static readonly int[] Dark = { 17, 17, 20 };
    static readonly int[] Beak = { 44, 42, 40 };

    // The outlines, x and y by turns in texels of the square.
    static readonly float[] BodyAbove = { 15.5f, 1, 17, 5, 18.5f, 7, 18.5f, 10, 20, 13, 20, 19, 18, 23, 20, 30, 17.5f, 31,
                                          13.5f, 31, 11, 30, 13, 23, 11, 19, 11, 13, 12.5f, 10, 12.5f, 7, 14, 5 };
    static readonly float[] BodyAside = { 31, 14.5f, 26.5f, 12.5f, 24, 11.5f, 21.5f, 12, 18, 13, 12, 14, 7, 15.5f, 0.5f, 15.5f,
                                          0.5f, 18, 7, 18.5f, 12, 20.5f, 17, 20.5f, 21, 18.5f, 24, 16.5f, 26.5f, 16 };
    // The front edge from the root to the tip, then the ends of the long feathers like fingers, then the back edge.
    static readonly float[] Wing = { 0, 9, 7, 7, 14, 6, 21, 8, 28, 12, 31, 16, 27, 15.5f, 30, 20, 25, 18, 27, 23.5f, 22, 20,
                                     22.5f, 25, 18, 21, 16, 24, 13, 21.5f, 10, 24, 7, 22, 4, 24, 0, 22 };

    static bool IsInside(float[] outline, double x, double y)
    {
        bool isInside = false;
        int count = outline.Length / 2;
        for (int i = 0, j = count - 1; i < count; j = i++)
        {
            double xi = outline[i * 2], yi = outline[i * 2 + 1], xj = outline[j * 2], yj = outline[j * 2 + 1];
            if ((yi > y) != (yj > y) && x < (xj - xi) * (y - yi) / (yj - yi) + xi)
                isInside = !isInside;
        }
        return isInside;
    }

    static Color Shade(int[] color, double shade)
    {
        return Color.FromArgb(255, (int)Math.Min(255, color[0] * shade), (int)Math.Min(255, color[1] * shade),
                              (int)Math.Min(255, color[2] * shade));
    }

    static Color GetTexel(int part, int x, int y, Random random)
    {
        float[] outline = part == 0 ? BodyAbove : part == 1 ? BodyAside : Wing;
        double noise = 0.9 + random.NextDouble() * 0.2;
        if (!IsInside(outline, x + 0.5, y + 0.5))
            return Color.FromArgb(0, Feather[0], Feather[1], Feather[2]);
        switch (part)
        {
            case 0:
                if (y < 5)
                    return Shade(Beak, noise);
                // The back shines in the middle; the tail has dark lines between its feathers.
                if (y >= 23)
                    return Shade(x % 2 == 0 ? Dark : Feather, noise);
                return Shade(Math.Abs(x - 15) < 2 && y > 8 ? Shine : Feather, noise);
            case 1:
                if (x > 26)
                    return Shade(Beak, noise);
                if (x == 24 && y == 13)
                    return Color.FromArgb(255, 120, 116, 104);
                return Shade(y < 14 ? Shine : y > 17 ? Dark : Feather, noise);
            default:
                // The small feathers along the front shine; the long ones behind them are parted by dark lines, which fan
                // out towards the tip.
                if (y < 11 + x * 0.12)
                    return Shade((x + y) % 4 == 0 ? Feather : Shine, noise);
                double fan = x + (y - 10) * (x - 12) * -0.035;
                return Shade(((int)Math.Floor(fan)) % 3 == 0 ? Dark : Feather, noise);
        }
    }

    static Bitmap MakeTexture()
    {
        Bitmap bitmap = new Bitmap(Cell * PartCount, Cell, PixelFormat.Format32bppArgb);
        for (int part = 0; part < PartCount; part++)
        {
            Random random = new Random(7 + part);
            for (int y = 0; y < Cell; y++)
                for (int x = 0; x < Cell; x++)
                    bitmap.SetPixel(part * Cell + x, y, GetTexel(part, x, y, random));
        }
        return bitmap;
    }

    public static void Run(string effectsDirectory)
    {
        using (Bitmap texture = MakeTexture())
            texture.Save(Path.Combine(effectsDirectory, "Crow.png"), ImageFormat.Png);
    }

    // ---------- the preview: the crow put together as the game does it ----------

    // A point of the crow (x to its right, y up, z backwards, in texels) seen from a side: turned around the vertical by
    // yaw, tilted by pitch, without perspective.
    static PointF See(double x, double y, double z, double yaw, double pitch, double scale, PointF middle)
    {
        double sx = x * Math.Cos(yaw) + z * Math.Sin(yaw), sz = -x * Math.Sin(yaw) + z * Math.Cos(yaw);
        double sy = y * Math.Cos(pitch) + sz * Math.Sin(pitch);
        return new PointF((float)(middle.X + sx * scale), (float)(middle.Y - sy * scale));
    }

    static void DrawCrow(Graphics g, Bitmap texture, double flap, double yaw, double pitch, double scale, PointF middle)
    {
        // The two parts of a wing: how steeply the inner one stands, and the outer one, which comes after it.
        double inner = 0.75 * Math.Sin(flap), outer = inner + 0.6 * Math.Sin(flap - 1.1);
        for (int side = -1; side <= 1; side += 2)
        {
            double x0 = 2 * side, y0 = 0, x1 = x0 + side * 14 * Math.Cos(inner), y1 = 14 * Math.Sin(inner);
            double x2 = x1 + side * 18 * Math.Cos(outer), y2 = y1 + 18 * Math.Sin(outer);
            PointF[] innerQuad = { See(x0, y0, -13, yaw, pitch, scale, middle), See(x1, y1, -13, yaw, pitch, scale, middle),
                                   See(x0, y0, 19, yaw, pitch, scale, middle) };
            PointF[] outerQuad = { See(x1, y1, -13, yaw, pitch, scale, middle), See(x2, y2, -13, yaw, pitch, scale, middle),
                                   See(x1, y1, 19, yaw, pitch, scale, middle) };
            g.DrawImage(texture, innerQuad, new Rectangle(Cell * 2, 0, 14, Cell), GraphicsUnit.Pixel);
            g.DrawImage(texture, outerQuad, new Rectangle(Cell * 2 + 14, 0, 18, Cell), GraphicsUnit.Pixel);
        }
        PointF[] aside = { See(0, 16, 16, yaw, pitch, scale, middle), See(0, 16, -16, yaw, pitch, scale, middle),
                           See(0, -16, 16, yaw, pitch, scale, middle) };
        g.DrawImage(texture, aside, new Rectangle(Cell, 0, Cell, Cell), GraphicsUnit.Pixel);
        PointF[] above = { See(-16, 0, -16, yaw, pitch, scale, middle), See(16, 0, -16, yaw, pitch, scale, middle),
                           See(-16, 0, 16, yaw, pitch, scale, middle) };
        g.DrawImage(texture, above, new Rectangle(0, 0, Cell, Cell), GraphicsUnit.Pixel);
    }

    // The parts, then the crow at five moments of a stroke of its wings seen from below, aslant and from its side, and a
    // flock about as small as in the game.
    public static void RunPreview(string previewPath)
    {
        using (Bitmap texture = MakeTexture())
        using (Bitmap sheet = new Bitmap(1300, 860))
        using (Graphics g = Graphics.FromImage(sheet))
        using (LinearGradientBrush sky = new LinearGradientBrush(new Rectangle(0, 0, 1300, 860), Color.FromArgb(120, 130, 118),
                                                                 Color.FromArgb(60, 74, 66), 90.0f))
        {
            g.FillRectangle(sky, 0, 0, sheet.Width, sheet.Height);
            g.InterpolationMode = InterpolationMode.NearestNeighbor;
            g.PixelOffsetMode = PixelOffsetMode.Half;
            g.DrawImage(texture, new Rectangle(20, 10, Cell * PartCount * 7, Cell * 7));
            double[][] views = { new[] { 0.0, 1.35 }, new[] { 0.8, 0.5 }, new[] { 1.45, 0.12 } };
            for (int row = 0; row < views.Length; row++)
                for (int moment = 0; moment < 5; moment++)
                    DrawCrow(g, texture, moment * Math.PI * 2 / 5 + 1.2, views[row][0], views[row][1], 3.4,
                             new PointF(140 + moment * 255, 330 + row * 200));
            Random random = new Random(3);
            for (int index = 0; index < 9; index++)
                DrawCrow(g, texture, random.NextDouble() * 6.3, 0.9 + random.NextDouble() * 0.4, 0.5, 0.45,
                         new PointF(800 + random.Next(440), 40 + random.Next(150)));
            sheet.Save(previewPath, ImageFormat.Png);
        }
    }
}
