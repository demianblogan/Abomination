using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Text;

// The textures of the water of the lake and the rivers (see Assets/Shaders/Water.frag):
//   Water.png         the color of the water in the editor and its murk (a dark green-brown, the palette of the level);
//   Water_Normal.png  ripples: which way the surface faces at every texel, tiling on every side. 64 x 64 texels, drawn
//                     without smoothing like the other textures (the choice of the preview, see RunPreview).
//
// The ripples are a sum of waves (sines) running in many directions, the longer ones higher (as wind waves are): its
// height h(x, y) = sum of a * sin(2 pi (kx x + ky y) / size + phase). Every wave has whole numbers of crests across the
// texture (kx, ky), so the sum tiles without a seam. The normal comes from the slopes of the height, worked out exactly
// (the derivative of a sine is a cosine), not from neighbouring texels: (-dh/dx, -dh/dy, 1), made length 1, stored as
// 0..255 per axis (x red, y green, z blue: the usual "tangent space" normal map, z out of the surface).
//
// Written for the C# compiler built into Windows PowerShell (C# 5).
public static class WaterTextures
{
    const int WaveCount = 48;

    // How steep the ripples are: the slopes are multiplied by it.
    const double Steepness = 0.5;

    class Wave { public int Kx, Ky; public double Amplitude, Phase; }

    static Wave[] MakeWaves(int seed)
    {
        Random random = new Random(seed);
        Wave[] waves = new Wave[WaveCount];
        for (int i = 0; i < WaveCount; i++)
        {
            // Whole numbers of crests, 2 to 11 along the texture; the wind blows mostly along x, so the crests of most
            // waves lie across it.
            int kx, ky;
            do
            {
                kx = random.Next(-11, 12);
                ky = random.Next(-6, 7);
            } while (Math.Abs(kx) + Math.Abs(ky) < 2);
            double length = Math.Sqrt(kx * kx + ky * ky);
            waves[i] = new Wave {
                Kx = kx, Ky = ky,
                // The slope of a wave is its height times its number of crests: 1 / length^1.6 keeps the short ripples
                // visible without letting them drown the long ones.
                Amplitude = Math.Pow(length, -1.6) * (0.6 + 0.4 * random.NextDouble()),
                Phase = random.NextDouble() * 2 * Math.PI };
        }
        return waves;
    }

    // The normal of the surface at (x, y) of a texture of size texels (x, y may be fractions: the middle of a texel).
    static void CalculateNormal(Wave[] waves, double x, double y, double size, out double nx, out double ny, out double nz)
    {
        double slopeX = 0, slopeY = 0;
        foreach (Wave w in waves)
        {
            double angle = 2 * Math.PI * (w.Kx * x + w.Ky * y) / size + w.Phase;
            double c = Math.Cos(angle) * w.Amplitude * 2 * Math.PI;
            slopeX += c * w.Kx;
            slopeY += c * w.Ky;
        }
        nx = -slopeX * Steepness / 8; ny = -slopeY * Steepness / 8; nz = 1;
        double length = Math.Sqrt(nx * nx + ny * ny + nz * nz);
        nx /= length; ny /= length; nz /= length;
    }

    static Bitmap MakeNormalMap(Wave[] waves, int size)
    {
        Bitmap bitmap = new Bitmap(size, size, PixelFormat.Format32bppArgb);
        for (int y = 0; y < size; y++)
            for (int x = 0; x < size; x++)
            {
                double nx, ny, nz;
                // The waves are worked out over a texture of 256 texels, whatever the size: the smaller texture is the
                // same ripples in fewer, larger texels.
                double scale = 256.0 / size;
                CalculateNormal(waves, (x + 0.5) * scale, (y + 0.5) * scale, 256.0, out nx, out ny, out nz);
                bitmap.SetPixel(x, y, Color.FromArgb(255, ToByte(nx), ToByte(ny), ToByte(nz)));
            }
        return bitmap;
    }

    static int ToByte(double v)
    {
        return Math.Max(0, Math.Min(255, (int)Math.Round((v * 0.5 + 0.5) * 255)));
    }

    // The color: a dark green-brown, a little lighter and darker in soft patches, so the editor shows water.
    static Bitmap MakeColor(int size, int seed)
    {
        Random random = new Random(seed);
        Bitmap bitmap = new Bitmap(size, size, PixelFormat.Format32bppArgb);
        for (int y = 0; y < size; y++)
            for (int x = 0; x < size; x++)
            {
                double patch = 0.5 + 0.25 * Math.Sin(2 * Math.PI * (x * 2 + y) / size) * Math.Cos(2 * Math.PI * y * 3 / size);
                double v = 0.9 + 0.2 * patch + 0.04 * (random.NextDouble() - 0.5);
                bitmap.SetPixel(x, y, Color.FromArgb(255, (int)(46 * v), (int)(58 * v), (int)(44 * v)));
            }
        return bitmap;
    }

    public static void Run(string textureDirectory)
    {
        Wave[] waves = MakeWaves(29);
        using (Bitmap normal = MakeNormalMap(waves, 64))
            normal.Save(Path.Combine(textureDirectory, "Water_Normal.png"), ImageFormat.Png);
        using (Bitmap color = MakeColor(64, 29))
            color.Save(Path.Combine(textureDirectory, "Water.png"), ImageFormat.Png);
    }

    // A page that shows the water moving, in two kinds: the ripples of a texture of 64 texels drawn without smoothing
    // (pixels, like the other textures) and of 256 texels drawn smoothly. Both images are put into the page (templatePath)
    // itself, in place of PIXEL_MAP and SMOOTH_MAP.
    public static void RunPreview(string templatePath, string previewPath)
    {
        Wave[] waves = MakeWaves(29);
        string pixel, smooth;
        using (Bitmap small = MakeNormalMap(waves, 64)) pixel = ToDataUri(small);
        using (Bitmap large = MakeNormalMap(waves, 256)) smooth = ToDataUri(large);
        string page = File.ReadAllText(templatePath).Replace("PIXEL_MAP", pixel).Replace("SMOOTH_MAP", smooth);
        Directory.CreateDirectory(Path.GetDirectoryName(previewPath));
        File.WriteAllText(previewPath, page, Encoding.UTF8);
    }

    static string ToDataUri(Bitmap bitmap)
    {
        using (MemoryStream stream = new MemoryStream())
        {
            bitmap.Save(stream, ImageFormat.Png);
            return "data:image/png;base64," + Convert.ToBase64String(stream.ToArray());
        }
    }
}
