using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;

// The noise the wisps of fog are made of (see Gameplay::FogWisps and Sprite.frag): soft lumps with finer ones in them,
// grey, tiling both ways. The shader lays two pieces of it over each other, drifting apart, and cuts the shape of a wisp
// out of them, so the wisp churns slowly and none looks like another. Read smoothly, not in crisp texels: fog has none.
//   FogNoise   128 x 128. Written for the C# compiler of Windows PowerShell (C# 5).
public static class FogTextures
{
    const int Size = 128;

    static double Rand(int x, int y, int seed)
    {
        unchecked
        {
            uint h = (uint)(x * 374761393 + y * 668265263 + seed * 1442695041);
            h = (h ^ (h >> 13)) * 1274126177u;
            h ^= h >> 16;
            return (h & 0xFFFFFF) / 16777216.0;
        }
    }

    // Value noise on a lattice of cells x cells over the picture, blended smoothly; the lattice wraps around, so it tiles.
    static double Noise(double u, double v, int cells, int seed)
    {
        double x = u * cells, y = v * cells;
        int ix = (int)Math.Floor(x), iy = (int)Math.Floor(y);
        double tx = x - ix, ty = y - iy;
        tx = tx * tx * tx * (tx * (tx * 6 - 15) + 10);
        ty = ty * ty * ty * (ty * (ty * 6 - 15) + 10);
        Func<int, int, double> at = (cx, cy) => Rand((cx % cells + cells) % cells, (cy % cells + cells) % cells, seed);
        double low = at(ix, iy) + (at(ix + 1, iy) - at(ix, iy)) * tx;
        double high = at(ix, iy + 1) + (at(ix + 1, iy + 1) - at(ix, iy + 1)) * tx;
        return low + (high - low) * ty;
    }

    public static void Run(string effectsDirectory)
    {
        double[,] value = new double[Size, Size];
        double least = 1, most = 0;
        for (int y = 0; y < Size; y++)
            for (int x = 0; x < Size; x++)
            {
                double sum = 0, weight = 0.5;
                for (int octave = 0; octave < 4; octave++, weight *= 0.5)
                    sum += weight * Noise((x + 0.5) / Size, (y + 0.5) / Size, 4 << octave, 31 + octave);
                value[x, y] = sum;
                least = Math.Min(least, sum);
                most = Math.Max(most, sum);
            }

        // Stretched over the whole range 0..255.
        using (Bitmap picture = new Bitmap(Size, Size, PixelFormat.Format32bppArgb))
        {
            for (int y = 0; y < Size; y++)
                for (int x = 0; x < Size; x++)
                {
                    int grey = (int)Math.Round((value[x, y] - least) / (most - least) * 255);
                    picture.SetPixel(x, y, Color.FromArgb(255, grey, grey, grey));
                }
            picture.Save(Path.Combine(effectsDirectory, "FogNoise.png"), ImageFormat.Png);
        }
    }
}
