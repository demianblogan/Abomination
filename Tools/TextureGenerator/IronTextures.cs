using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;

// The rusty iron of the level (Metal_RustyIron: the fences, the gates and the iron crosses of the graveyard, the straps of
// the doors): dark wrought iron under blotches of rust, pitted, 64 x 64 texels, repeating without a seam. The texture it
// replaces was one bar cut out of a picture of a fence and stretched to the square: it was all streaks along one
// direction, and on a post standing upright, or on a cross, the streaks lay across it, a stretched picture. This one has
// no direction: blotches of noise, round on average, so it looks the same on any face, whichever way the face turns.
//   iron   dark grey-brown, a little lighter and darker in small patches (the hammered surface)
//   rust   brown to orange in blotches of a few texels to a quarter of the square, darker at their middle (thick, flaky)
//   pits   single dark texels, thicker in the rust
// The colors are those of the old texture (its average and its lightest rust), in the palette of the level. Written for
// the C# compiler of Windows PowerShell (C# 5).
public static class IronTextures
{
    public const int Size = 128;

    // The colors of the background of Trim_IronBand (the iron of the gate of the courtyard), measured.
    static readonly double[] IronDark = { 40, 35, 27 };
    static readonly double[] Iron = { 74, 60, 40 };
    static readonly double[] Patina = { 76, 72, 44 };
    static readonly double[] Rust = { 84, 58, 36 };
    static readonly double[] RustLight = { 104, 66, 38 };

    static int Clamp(double value) { return Math.Max(0, Math.Min(255, (int)Math.Round(value))); }

    static double[] Mix(double[] a, double[] b, double t)
    {
        t = Math.Max(0.0, Math.Min(1.0, t));
        return new[] { a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t };
    }

    // Value noise that repeats every period texels (period divides Size): random values at the corners of a grid of cells,
    // blended smoothly between them (smoothstep), the grid wrapped round at the period so the texture has no seam.
    class Noise
    {
        readonly double[,] values;
        readonly int period;
        readonly double cell;

        public Noise(Random random, int period)
        {
            this.period = period;
            cell = (double)Size / period;
            values = new double[period, period];
            for (int y = 0; y < period; y++)
                for (int x = 0; x < period; x++)
                    values[x, y] = random.NextDouble();
        }

        public double At(int x, int y)
        {
            double u = x / cell, v = y / cell;
            int x0 = (int)Math.Floor(u), y0 = (int)Math.Floor(v);
            double fx = u - x0, fy = v - y0;
            fx = fx * fx * (3 - 2 * fx);
            fy = fy * fy * (3 - 2 * fy);
            int x1 = (x0 + 1) % period, y1 = (y0 + 1) % period;
            x0 %= period;
            y0 %= period;
            double top = values[x0, y0] + (values[x1, y0] - values[x0, y0]) * fx;
            double bottom = values[x0, y1] + (values[x1, y1] - values[x0, y1]) * fx;
            return top + (bottom - top) * fy;
        }
    }

    public static Bitmap MakeTexture()
    {
        Random random = new Random(1906);
        // The noises, each repeating within the square: blotches of rust (an eighth, a sixteenth, a thirty-second of it, summed so
        // the rust is uneven at every size), patches of the olive patina, and the hammered grain of the iron.
        Noise rustLarge = new Noise(random, 16), rustMiddle = new Noise(random, 32), rustSmall = new Noise(random, 64);
        Noise patina = new Noise(random, 16), patinaSmall = new Noise(random, 64);
        Noise grain = new Noise(random, 64);
        Bitmap texture = new Bitmap(Size, Size);
        for (int y = 0; y < Size; y++)
            for (int x = 0; x < Size; x++)
            {
                // The iron: dark brown, lighter and darker in the grain, and every texel a little different on its own
                // (the mottle of Trim_IronBand, which a smooth noise alone lacked: the texture looked blurred).
                double[] color = Mix(IronDark, Iron, grain.At(x, y) * 1.4 - 0.2);
                double speck = random.NextDouble() - 0.5;
                color = new[] { color[0] + speck * 18, color[1] + speck * 14, color[2] + speck * 9 };

                // The olive patina in patches, flecked.
                double green = 0.6 * patina.At(x, y) + 0.4 * patinaSmall.At(x, y);
                if (green > 0.52)
                    color = Mix(color, Patina, (green - 0.52) / 0.25 * (0.6 + 0.4 * random.NextDouble()));

                // The rust over it where the blotches rise above 0.57: a thin brown film at their edge, thick and orange
                // inside, its flakes lighter or darker texel by texel.
                double rustiness = 0.5 * rustLarge.At(x, y) + 0.3 * rustMiddle.At(x, y) + 0.2 * rustSmall.At(x, y);
                double cover = (rustiness - 0.57) / 0.12;
                if (cover > 0)
                {
                    double[] rust = Mix(Rust, RustLight, rustSmall.At(x, y) * 1.6 - 0.4 + (random.NextDouble() - 0.5) * 0.6);
                    color = Mix(color, rust, Math.Min(cover, 0.7));
                }

                // The pits: single dark texels.
                if (random.NextDouble() < 0.04)
                    color = Mix(color, IronDark, 0.7);

                texture.SetPixel(x, y, Color.FromArgb(255, Clamp(color[0]), Clamp(color[1]), Clamp(color[2])));
            }
        return texture;
    }

    public static void Run(string textureDirectory)
    {
        using (Bitmap texture = MakeTexture())
            texture.Save(Path.Combine(textureDirectory, "Metal_RustyIron.png"), ImageFormat.Png);
    }

    // A sheet to judge it: the old texture and the new one, each repeated 3 x 3 at 4 times the size, drawn without
    // smoothing as the game draws them; under them the new one on a post (a strip 8 texels wide, upright) and on the
    // bars between posts (lying).
    public static void RunPreview(string oldTexturePath, string previewPath)
    {
        const int Scale = 4, Tile = Size * Scale, Gap = 12;
        using (Bitmap oldTexture = new Bitmap(oldTexturePath))
        using (Bitmap texture = MakeTexture())
        using (Bitmap sheet = new Bitmap(Gap + 2 * (3 * Tile + Gap), Gap + 3 * Tile + Gap))
        {
            using (Graphics g = Graphics.FromImage(sheet))
            {
                g.Clear(Color.FromArgb(24, 26, 22));
                g.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.NearestNeighbor;
                g.PixelOffsetMode = System.Drawing.Drawing2D.PixelOffsetMode.Half;
                Bitmap[] textures = { oldTexture, texture };
                for (int column = 0; column < 2; column++)
                    for (int ty = 0; ty < 3; ty++)
                        for (int tx = 0; tx < 3; tx++)
                            g.DrawImage(textures[column], new Rectangle(Gap + column * (3 * Tile + Gap) + tx * Tile,
                                                                        Gap + ty * Tile, Tile, Tile));
            }
            sheet.Save(previewPath, ImageFormat.Png);
        }
    }
}
