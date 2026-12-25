// The blood: a drop with its tail, a scrap of flesh and three stains (see Gameplay/Effects/Blood.h). Few texels and few
// colors, dark on the screen: the enemies are red, and blood brighter than they are hides them. The colors here are lighter
// than that, for the light of the level darkens them (a red of 0x4B on the screen is about 0x8C here).

using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;

public static class BloodTextures
{
    static readonly Color Dark = Color.FromArgb(255, 0x5A, 0x08, 0x08);
    static readonly Color Middle = Color.FromArgb(255, 0x7A, 0x0D, 0x0C);
    static readonly Color Light = Color.FromArgb(255, 0x9A, 0x14, 0x12);
    static readonly Color Fat = Color.FromArgb(255, 0xB4, 0xA0, 0x86);
    static readonly Color Empty = Color.FromArgb(0, 0x5A, 0x08, 0x08);

    static double Rand(int x, int y, int seed)
    {
        unchecked
        {
            uint h = (uint)(x * 374761393 + y * 668265263 + seed * 1442695041);
            h = (h ^ (h >> 13)) * 1274126177u;
            return ((h ^ (h >> 16)) & 0xFFFFFF) / 16777216.0;
        }
    }

    // A picture drawn in letters: d, m, l (dark, middle, light), f (fat), anything else is empty.
    static Bitmap Draw(string[] rows)
    {
        Bitmap bmp = new Bitmap(rows[0].Length, rows.Length, PixelFormat.Format32bppArgb);
        for (int y = 0; y < rows.Length; y++)
            for (int x = 0; x < rows[y].Length; x++)
            {
                char c = rows[y][x];
                bmp.SetPixel(x, y, c == 'd' ? Dark : c == 'm' ? Middle : c == 'l' ? Light : c == 'f' ? Fat : Empty);
            }
        return bmp;
    }

    // A stain: an uneven blot, dark in the middle, thinner (see-through) at its rim, with a few splashes around it.
    static Bitmap Stain(int size, int seed)
    {
        Bitmap bmp = new Bitmap(size, size, PixelFormat.Format32bppArgb);
        double phase = Rand(1, 2, seed) * 6.28;
        for (int y = 0; y < size; y++)
            for (int x = 0; x < size; x++)
            {
                double u = (x + 0.5) / size * 2 - 1, v = (y + 0.5) / size * 2 - 1;
                double r = Math.Sqrt(u * u + v * v), angle = Math.Atan2(v, u);
                double edge = 0.62 * (1 + 0.28 * Math.Sin(angle * 3 + phase) + 0.2 * Math.Sin(angle * 5 + phase * 2));
                bool isSplash = r > edge && r < 0.95 && Rand(x, y, seed + 1) < 0.07;
                if (r > edge && !isSplash) { bmp.SetPixel(x, y, Empty); continue; }
                Color color = r < edge * 0.5 || Rand(x, y, seed + 2) < 0.75 ? Dark : Middle;
                bmp.SetPixel(x, y, Color.FromArgb(r > edge * 0.75 ? 150 : 225, color));
            }
        return bmp;
    }

    // Writes the textures into effectsDirectory (Assets/Textures/Effects).
    public static void Run(string effectsDirectory)
    {
        Directory.CreateDirectory(effectsDirectory);
        string[] drop = { "....ddmm", ".ddmmmll", "ddmmmmll", "...dddmm" };
        string[] flesh = { "..dmm...", ".dmllmd.", "dmlfflmd", "mllfmlld", "dmmllmmd", ".dmdlmd.", "..dmmd..", "...dd..." };
        string[] names = { "BloodDrop", "Flesh", "BloodStainSmall", "BloodStainMedium", "BloodStainLarge" };
        Bitmap[] textures = { Draw(drop), Draw(flesh), Stain(8, 31), Stain(12, 32), Stain(20, 33) };
        for (int i = 0; i < names.Length; i++)
            textures[i].Save(Path.Combine(effectsDirectory, names[i] + ".png"), ImageFormat.Png);
    }
}
