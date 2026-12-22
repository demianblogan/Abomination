using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;

// Draws the flash at the muzzle of the shotgun: a sheet of four different flashes (the columns), each in the three moments
// of its short life (the rows, from the top): the burst, the flames torn apart, the last wisps. The game shows one column a
// shot, turned at random (see Gameplay::AddMuzzleFlash), so no two shots look the same.
//
// Written for the C# compiler built into Windows PowerShell (C# 5): no string interpolation, no tuples.
public static class MuzzleFlashTextures
{
    const int Cell = 64;
    const int Shots = 4;
    const int Moments = 3;

    static double Rand(int x, int y, int seed)
    {
        unchecked
        {
            uint h = (uint)(x * 374761393 + y * 668265263 + seed * 1442695041);
            h = (h ^ (h >> 13)) * 1274126177u;
            return ((h ^ (h >> 16)) & 0xFFFFFF) / 16777216.0;
        }
    }

    // Smooth noise 0..1 and a few octaves of it.
    static double Noise(double x, double y, int seed)
    {
        int x0 = (int)Math.Floor(x), y0 = (int)Math.Floor(y);
        double tx = x - x0, ty = y - y0;
        tx = tx * tx * (3 - 2 * tx);
        ty = ty * ty * (3 - 2 * ty);
        double top = Rand(x0, y0, seed) * (1 - tx) + Rand(x0 + 1, y0, seed) * tx;
        double bottom = Rand(x0, y0 + 1, seed) * (1 - tx) + Rand(x0 + 1, y0 + 1, seed) * tx;
        return top * (1 - ty) + bottom * ty;
    }

    static double Fbm(double x, double y, int seed)
    {
        return (Noise(x, y, seed) + Noise(x * 2, y * 2, seed + 7) * 0.5 + Noise(x * 4, y * 4, seed + 13) * 0.25) / 1.75;
    }

    // The color of fire by its heat (0: nothing, 1: white-hot): dark red, orange, yellow, nearly white.
    static Color Fire(double heat)
    {
        heat = Math.Max(0, Math.Min(1, heat));
        double[] stops = { 0.0, 0.22, 0.45, 0.70, 1.0 };
        int[,] colors = { { 90, 22, 6 }, { 186, 62, 14 }, { 244, 138, 34 }, { 255, 206, 92 }, { 255, 246, 214 } };
        int k = 0;
        while (k < 3 && heat > stops[k + 1]) k++;
        double t = (heat - stops[k]) / (stops[k + 1] - stops[k]);
        int[] c = new int[3];
        for (int i = 0; i < 3; i++)
            c[i] = Math.Min(255, (int)Math.Round((colors[k, i] + (colors[k + 1, i] - colors[k, i]) * t) / 6.0) * 6);
        // The edges fade in steps, not smoothly, as everything drawn for the game.
        int alpha = (int)Math.Round(Math.Min(1, heat * 3.2) * 8) * 32;
        return Color.FromArgb(Math.Min(255, alpha), c[0], c[1], c[2]);
    }

    // How hot the flash is at a point (-1..1 on both axes) at a moment (0..2). spikes: how many tongues of fire it has.
    static double Heat(double px, double py, int moment, int seed, int spikes)
    {
        double r = Math.Sqrt(px * px + py * py);
        // The place is pushed about by noise: the flames curl instead of running straight.
        double push = 0.10 + 0.10 * moment;
        double x = px + (Fbm(px * 3 + 9, py * 3 + 9, seed + 50) - 0.5) * 2 * push * r * 2;
        double y = py + (Fbm(px * 3 + 40, py * 3 + 40, seed + 60) - 0.5) * 2 * push * r * 2;
        double a = Math.Atan2(y, x);
        r = Math.Sqrt(x * x + y * y);

        double tongues = 0;
        for (int i = 0; i < spikes; i++)
        {
            double angle = 2 * Math.PI * (i + (Rand(i, 1, seed) - 0.5) * 0.9) / spikes;
            double length = (0.55 + 0.42 * Rand(i, 2, seed)) * (moment == 0 ? 0.95 : 1.0);
            double width = 0.22 + 0.24 * Rand(i, 3, seed);
            double da = Math.Atan2(Math.Sin(a - angle), Math.Cos(a - angle));
            // As wide as a tongue at its root, a point at its end.
            double along = r / length;
            if (along >= 1) continue;
            double across = Math.Abs(da) * r / (width * Math.Pow(1 - along, 0.8) * 0.8 + 0.001);
            double one = (1 - along * 0.75) * Math.Max(0, 1 - across * across);
            tongues = Math.Max(tongues, one);
        }
        // The round fire is torn too: its edge reaches out here and there.
        double reach = 0.5 * (0.55 + 0.9 * Fbm(Math.Cos(a) * 2.2 + 70, Math.Sin(a) * 2.2 + 70, seed + 150));
        double core = Math.Max(0, 1 - Math.Pow(r / reach, 1.4));
        double streaks = Fbm(a * 3.2 + 20, r * 3.5 - moment * 1.3 + 20, seed + 90);
        double lumps = Fbm(x * 5 + 30, y * 5 + 30, seed + 120);

        if (moment == 0)
            return Math.Max(core * 1.45, Math.Min(1, tongues * 1.05 + core * 0.4)) -
                   lumps * (0.10 + 0.75 * r) - streaks * 0.10;
        if (moment == 1)
            return Math.Max(core * 0.85, tongues * 0.85) - Math.Max(0, lumps - 0.30) * 1.1 - streaks * 0.15;
        // The middle has burnt out: thin wisps further out.
        double ring = Math.Max(0, 1 - Math.Abs(r - 0.42) / 0.34);
        return ring * 0.62 * (0.4 + tongues) - Math.Max(0, lumps - 0.36) * 1.5;
    }

    static Bitmap Sheet(int seed, int spikes)
    {
        Bitmap sheet = new Bitmap(Cell * Shots, Cell * Moments, PixelFormat.Format32bppArgb);
        for (int shot = 0; shot < Shots; shot++)
            for (int moment = 0; moment < Moments; moment++)
                for (int y = 0; y < Cell; y++)
                    for (int x = 0; x < Cell; x++)
                    {
                        // A little smaller than its cell: no flame reaches the next one.
                        double px = ((x + 0.5) / Cell * 2 - 1) * 1.05, py = ((y + 0.5) / Cell * 2 - 1) * 1.05;
                        double heat = Heat(px, py, moment, seed + shot * 31, spikes + shot % 2);
                        double edge = Math.Sqrt(px * px + py * py);
                        heat *= Math.Max(0, Math.Min(1, (1.0 - edge) * 8));
                        Color color = heat < 0.04 ? Color.FromArgb(0, 0, 0, 0) : Fire(heat);
                        sheet.SetPixel(shot * Cell + x, moment * Cell + y, color);
                    }
        return sheet;
    }

    // Writes MuzzleFlash.png into directory.
    public static void Run(string directory)
    {
        Directory.CreateDirectory(directory);
        Sheet(11, 8).Save(Path.Combine(directory, "MuzzleFlash.png"), ImageFormat.Png);
    }
}
