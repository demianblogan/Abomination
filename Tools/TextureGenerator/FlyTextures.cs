using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;

// A fly from above, 16 x 16 texels, its head at the top (see Gameplay::Flies): a dark body with the green shine of a blowfly,
// red eyes, and two grey wings half spread. Every texel fully opaque or fully transparent. Written for the C# compiler of
// Windows PowerShell (C# 5).
public static class FlyTextures
{
    // . nothing, e eye, h head, b body, g its shine, w wing, v a vein of a wing
    static readonly string[] Picture = {
        "................",
        "................",
        "......ehhe......",
        "......ehhe......",
        "......bbbb......",
        ".....bbggbb.....",
        "...wwbbggbbww...",
        "..wwwwbggbwwww..",
        ".wwvwwbbbbwwvww.",
        ".wvwwwbggbwwwvw.",
        "wwwwvwbggbwvwwww",
        "wwwvw.bggb.wvwww",
        ".www..bbbb..www.",
        "......bbbb......",
        ".......bb.......",
        "................" };

    static Color GetColor(char kind)
    {
        switch (kind)
        {
            case 'e': return Color.FromArgb(255, 74, 24, 18);
            case 'h': return Color.FromArgb(255, 22, 22, 20);
            case 'b': return Color.FromArgb(255, 18, 20, 18);
            case 'g': return Color.FromArgb(255, 38, 54, 40);
            case 'w': return Color.FromArgb(255, 84, 88, 82);
            case 'v': return Color.FromArgb(255, 56, 58, 54);
            default: return Color.FromArgb(0, 18, 20, 18);
        }
    }

    public static void Run(string effectsDirectory)
    {
        using (Bitmap texture = new Bitmap(16, 16, PixelFormat.Format32bppArgb))
        {
            for (int y = 0; y < 16; y++)
                for (int x = 0; x < 16; x++)
                    texture.SetPixel(x, y, GetColor(Picture[y][x]));
            texture.Save(Path.Combine(effectsDirectory, "Fly.png"), ImageFormat.Png);
        }
    }
}
