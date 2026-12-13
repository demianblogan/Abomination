using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;

// The puddles on the streets and the square (see Tools/LevelBuilder/Puddles.cs): murky rain water standing in the dips of
// the mud and between the stones, almost a mirror (see the screen-space reflections, Renderer::ScreenReflections).
//   Puddle_A, Puddle_B, Puddle_C   three shapes of a puddle: the color of the water (dark green-brown, between the water
//                                  of the lake and the mud), and its shape cut out by the alpha (0 outside: the level
//                                  cuts such texels away, as its grilles); a lighter rim where it is shallow and the
//                                  bottom shows, and a few specks of scum floating on it.
//   Puddle_X_MetalRough            how smooth it is: water 0.04 (a mirror), the shallow rim 0.15, the scum 0.6 (dull).
//
// 64 x 64, one pixel a map unit (3 cm): a puddle up to 2 m across, laid on a brush of its size (smaller ones are
// scaled down). Not tiling: a picture, like a window. Written for the C# compiler of Windows PowerShell (C# 5).
public static class PuddleTextures
{
    const int Size = 64;

    // The colors (sRGB): deep water, the shallow rim, the scum.
    static readonly int[] Deep = { 34, 40, 30 };
    static readonly int[] Shallow = { 58, 56, 40 };
    static readonly int[] Scum = { 74, 78, 48 };

    // ---------- noise ----------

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

    // Value noise: random values on a lattice cell texels apart, blended smoothly between them (smoothstep).
    static double Noise(double x, double y, double cell, int seed)
    {
        double fx = x / cell, fy = y / cell;
        int ix = (int)Math.Floor(fx), iy = (int)Math.Floor(fy);
        double tx = fx - ix, ty = fy - iy;
        tx = tx * tx * (3 - 2 * tx);
        ty = ty * ty * (3 - 2 * ty);
        double a = Rand(ix, iy, seed), b = Rand(ix + 1, iy, seed), c = Rand(ix, iy + 1, seed), d = Rand(ix + 1, iy + 1, seed);
        return (a + (b - a) * tx) + ((c + (d - c) * tx) - (a + (b - a) * tx)) * ty;
    }

    // Three octaves: big lobes, smaller bays, a ragged edge.
    static double Fractal(double x, double y, int seed)
    {
        return 0.55 * Noise(x, y, 16, seed) + 0.3 * Noise(x, y, 8, seed + 1) + 0.15 * Noise(x, y, 4, seed + 2);
    }

    // ---------- one puddle ----------

    // How deep the water is at every texel (0 or less: dry), from a blob: the closer to the middle the deeper, the edge
    // bent in and out by the noise. stretch makes it longer one way (a puddle in a rut).
    static double[,] MakeDepth(int seed, double stretch)
    {
        double[,] depth = new double[Size, Size];
        double middle = (Size - 1) / 2.0;
        for (int y = 0; y < Size; y++)
            for (int x = 0; x < Size; x++)
            {
                double dx = (x - middle) / (middle - 2), dy = (y - middle) / (middle - 2) * stretch;
                double radius = Math.Sqrt(dx * dx + dy * dy);
                depth[x, y] = 1.0 - radius - 0.9 * (Fractal(x, y, seed) - 0.5) * 2 * 0.5 - 0.08;
                // Never to the very edge of the picture: the texels there would be cut off in a line.
                if (x < 2 || y < 2 || x >= Size - 2 || y >= Size - 2)
                    depth[x, y] = -1;
            }
        return depth;
    }

    static Color Mix(int[] a, int[] b, double t, double shade)
    {
        Func<int, int> channel = i => Math.Max(0, Math.Min(255, (int)Math.Round((a[i] + (b[i] - a[i]) * t) * shade)));
        return Color.FromArgb(255, channel(0), channel(1), channel(2));
    }

    static void MakePuddle(int seed, double stretch, out Bitmap color, out Bitmap metalRough)
    {
        double[,] depth = MakeDepth(seed, stretch);
        color = new Bitmap(Size, Size, PixelFormat.Format32bppArgb);
        metalRough = new Bitmap(Size, Size, PixelFormat.Format32bppArgb);
        for (int y = 0; y < Size; y++)
            for (int x = 0; x < Size; x++)
            {
                double d = depth[x, y];
                if (d <= 0)
                {
                    color.SetPixel(x, y, Color.FromArgb(0, Shallow[0], Shallow[1], Shallow[2]));
                    metalRough.SetPixel(x, y, Color.FromArgb(255, 255, 255, 0));
                    continue;
                }

                // Shallow within the outer sixth: the bottom shows through, lighter; deeper inside, a little darker
                // still, with a slow shading over the water so it is not one flat color.
                double shallow = Math.Max(0, 1 - d / 0.16);
                double shade = 0.92 + 0.16 * Noise(x, y, 10, seed + 7);
                int roughness = (int)Math.Round((0.04 + 0.11 * shallow) * 255);
                Color c = Mix(Deep, Shallow, shallow, shade);

                // A speck of scum: a few texels, here and there, not on the rim.
                if (shallow <= 0 && Rand(x, y, seed + 11) < 0.05 * Math.Max(0, Noise(x, y, 6, seed + 13) - 0.65))
                {
                    c = Mix(Scum, Shallow, 0.3 * Rand(x, y, seed + 17), 1.0);
                    roughness = (int)Math.Round(0.6 * 255);
                }
                color.SetPixel(x, y, c);
                metalRough.SetPixel(x, y, Color.FromArgb(255, 255, roughness, 0));
            }
    }

    static readonly int[] Seeds = { 71, 113, 257 };
    static readonly double[] Stretches = { 1.0, 1.4, 2.4 };
    static readonly string[] Names = { "Puddle_A", "Puddle_B", "Puddle_C" };

    public static void Run(string textureDirectory)
    {
        for (int i = 0; i < Names.Length; i++)
        {
            Bitmap color, metalRough;
            MakePuddle(Seeds[i], Stretches[i], out color, out metalRough);
            color.Save(Path.Combine(textureDirectory, Names[i] + ".png"), ImageFormat.Png);
            metalRough.Save(Path.Combine(textureDirectory, Names[i] + "_MetalRough.png"), ImageFormat.Png);
        }
    }

    // A sheet to judge them: every puddle on the mud, the cobblestones and the flagstones of the level, 4 times larger,
    // drawn without smoothing as the game draws them; and its roughness beside (dark: a mirror).
    public static void RunPreview(string groundDirectory, string previewPath)
    {
        string[] grounds = { "Floor_Mud", "Floor_Cobblestones", "Floor_MossyFlagstone" };
        const int Scale = 4, Cell = Size * Scale, Gap = 8;
        Bitmap sheet = new Bitmap((Cell + Gap) * (grounds.Length + 1) + Gap, (Cell + Gap) * Names.Length + Gap);
        using (Graphics g = Graphics.FromImage(sheet))
        {
            g.Clear(Color.FromArgb(24, 26, 22));
            g.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.NearestNeighbor;
            g.PixelOffsetMode = System.Drawing.Drawing2D.PixelOffsetMode.Half;
            for (int i = 0; i < Names.Length; i++)
            {
                Bitmap color, metalRough;
                MakePuddle(Seeds[i], Stretches[i], out color, out metalRough);
                int top = Gap + i * (Cell + Gap);
                for (int k = 0; k < grounds.Length; k++)
                {
                    int left = Gap + k * (Cell + Gap);
                    g.SetClip(new Rectangle(left, top, Cell, Cell));
                    using (Bitmap ground = new Bitmap(Path.Combine(groundDirectory, grounds[k] + ".png")))
                        for (int ty = 0; ty < Size; ty += ground.Height)
                            for (int tx = 0; tx < Size; tx += ground.Width)
                                g.DrawImage(ground, new Rectangle(left + tx * Scale, top + ty * Scale,
                                                                  ground.Width * Scale, ground.Height * Scale));
                    g.DrawImage(color, new Rectangle(left, top, Cell, Cell));
                    g.ResetClip();
                }
                // The roughness: its green channel as gray.
                Bitmap gray = new Bitmap(Size, Size);
                for (int y = 0; y < Size; y++)
                    for (int x = 0; x < Size; x++)
                    {
                        int r = color.GetPixel(x, y).A == 0 ? 255 : metalRough.GetPixel(x, y).G;
                        gray.SetPixel(x, y, Color.FromArgb(r, r, r));
                    }
                g.DrawImage(gray, new Rectangle(Gap + grounds.Length * (Cell + Gap), top, Cell, Cell));
            }
        }
        sheet.Save(previewPath, ImageFormat.Png);
    }
}
