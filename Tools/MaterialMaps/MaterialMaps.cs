using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;

// Makes the maps of a material from its color texture (see Renderer::LoadMaterialByFileNames for the names):
//   <Name>_Normal.png      which way every texel faces, from the slopes of a height made of the brightness
//   <Name>_MetalRough.png  roughness (green) and metalness (blue), from the settings of the texture below
//   <Name>_Height.png      the height itself (white high, black low), for parallax occlusion mapping (masonry only)
//
// The height is a guess from the color: in these textures what is dark (mortar, cracks, the gaps between planks) lies
// deeper than what is light (the faces of stones and boards). Every texture has its own strength of relief and its own
// roughness, because a wet flagstone and dry plaster of the same brightness are not alike. Run it with Generate.ps1.
//
// Written for the C# compiler built into Windows PowerShell (C# 5): no string interpolation, no tuples.
public static class MaterialMaps
{
    // How the maps of one color texture are made.
    public class Settings
    {
        // How steep the relief is: the slope of the height is multiplied by it (0 flat; 2-4 for stone).
        public double Relief = 2.5;

        // The radius of the blur of the height in texels: it softens the noise of the color, so a speck of dirt is not a
        // bump. 0 keeps every texel.
        public int Blur = 1;

        // Roughness of the surface (0 a mirror, 1 fully matte) and how much it changes with the brightness: positive
        // makes the dark parts rougher (dirt in the gaps), negative smoother (water standing in the gaps).
        public double Roughness = 0.85;
        public double RoughnessFromDarkness = 0.1;

        // Metal: 0 none; for IronBand the dull, less saturated texels are iron (metal) and the bright brown and orange
        // ones rust.
        public bool IsIronMetal = false;

        // Parallax occlusion mapping: the height map is written only then, and a material with it gets parallax in the game
        // (see Renderer::LoadMaterialByFileNames). Only masonry: stones whose joints should hide behind them; parallax
        // reads the height many times per pixel.
        public bool HasParallax = false;

        // How deep the relief of parallax is, 0..1 of the depth the game gives every material: the height map is written
        // in the upper part of its range only (0.5: from white down to middle gray), so the deepest point lies higher. A floor
        // seen at a grazing angle looks bumpy with the full depth.
        public double ParallaxStrength = 1.0;

        // Masonry: the height of parallax from the joints instead of the brightness (see MakeJointHeight). The brightness
        // made every patch of moss and dirt a pit in the middle of a stone; a real stone is flat and only its edges round
        // off into the joint. JointShare is the darkest part of the texels taken for the joints (0.15: 15%), JointBevel how
        // many texels away from a joint the stone reaches its full height, SurfaceDetail how much of the brightness is
        // still left on the faces of the stones (0.1: a tenth of the depth), so they are not perfectly flat.
        public bool HasJoints = false;
        public double JointShare = 0.12;
        public int JointBevel = 4;
        public double SurfaceDetail = 0.1;

        // How the joints are found. True: as lines darker than the texels around them, which ignores large patches of
        // moss as dark as the joints (mossy masonry). False: as the darkest texels of the sharp color, not blurred: clean
        // stones whose joints are the darkest thing in the picture, with a light rim along their edges that the comparison
        // with the texels around would mistake for the stone being higher than its middle.
        public bool FindsJointsByContrast = true;

        // The roughness map is drawn with the color by the generator that knows which texel is what (the glass of the house
        // windows, see Tools/TextureGenerator/HouseTextures.cs): only the normal map is written here, Roughness unused.
        public bool HasOwnMetalRough = false;
    }

    // The settings of every texture of Episode 1, by the name of its file.
    public static Dictionary<string, Settings> CreateEpisode1Settings()
    {
        var settings = new Dictionary<string, Settings>();
        settings["Crate_Rotten"] = new Settings { Relief = 2.0, Roughness = 0.9 };
        settings["Door_Chapel"] = new Settings { Relief = 2.0, Roughness = 0.85 };
        settings["Floor_MossyFlagstone"] =
            new Settings { Relief = 2.5, Roughness = 0.85, HasParallax = true, ParallaxStrength = 0.5,
                           HasJoints = true };
        settings["Floor_Mud"] = new Settings { Relief = 1.5, Roughness = 0.55, RoughnessFromDarkness = -0.2 };
        settings["Floor_RottenPlanks"] = new Settings { Relief = 2.0, Roughness = 0.9 };
        // The wet flagstones: the stones a little glossy, the joints rough with dirt. Joints smoother than the stones (water
        // standing in them) were thin lines as smooth as a puddle: they reflected the bright sky of the probes and glowed
        // along every joint.
        settings["Floor_WetFlagstone"] =
            new Settings { Relief = 2.5, Roughness = 0.4, RoughnessFromDarkness = 0.15, HasParallax = true,
                           ParallaxStrength = 0.5, HasJoints = true, FindsJointsByContrast = false,
                           JointShare = 0.15, JointBevel = 2 };
        settings["Trim_Arches"] = new Settings { Relief = 3.0, Roughness = 0.85, HasParallax = true };
        settings["Trim_IronBand"] =
            new Settings { Relief = 2.5, Roughness = 0.55, RoughnessFromDarkness = 0.0, IsIronMetal = true };
        settings["Wall_CrackedPlaster"] = new Settings { Relief = 1.5, Roughness = 0.95, RoughnessFromDarkness = 0.0 };
        settings["Wall_GothicNiches"] = new Settings { Relief = 3.5, Roughness = 0.85, HasParallax = true };
        settings["Wall_MossyBlocks"] = new Settings { Relief = 3.0, Roughness = 0.85, HasParallax = true, HasJoints = true };
        settings["Wall_MossyBrick"] = new Settings { Relief = 3.0, Roughness = 0.85, HasParallax = true,
                                                       HasJoints = true, JointShare = 0.22, JointBevel = 2 };
        settings["Wall_RottenPlanks"] = new Settings { Relief = 2.0, Roughness = 0.9 };
        settings["Window_Chapel"] = new Settings { Relief = 1.0, Roughness = 0.4, RoughnessFromDarkness = 0.3 };
        settings["Window_RoseGlass"] = new Settings { Relief = 1.0, Roughness = 0.4, RoughnessFromDarkness = 0.3 };

        // The pillars and their bases: the same pictures as the blocks of the walls and the wet flagstones, without
        // parallax (the blocks also on the long walls of the island and the bridge outside, seen at a grazing angle). Parallax fakes depth inside one flat face; on the narrow faces of an octagonal pillar every face shows
        // its own relief, cut off at its edges like a picture behind glass. (A variant of the material without a copy of the
        // picture comes with material files, 0.6.)
        settings["Pillar_MossyBlocks"] = new Settings { Relief = 3.0, Roughness = 0.85 };
        settings["Pillar_WetFlagstone"] = new Settings { Relief = 2.5, Roughness = 0.4, RoughnessFromDarkness = 0.15 };

        // The shingles of the roof of the chapel: seen from far below, so no parallax.
        settings["Roof_Shingles"] = new Settings { Relief = 2.5, Roughness = 0.9 };

        // The graveyard and the grounds around the chapel (0.5). Parallax only on the cobblestones and the marble blocks:
        // loose ground (earth, grass, gravel, straw) has no joints to hide, and headstones, crosses and bars are narrow.
        settings["Floor_GraveEarth"] = new Settings { Relief = 2.0, Roughness = 0.95, RoughnessFromDarkness = 0.05 };
        settings["Floor_DeadGrass"] = new Settings { Relief = 1.5, Roughness = 0.95, RoughnessFromDarkness = 0.0 };
        settings["Floor_Gravel"] = new Settings { Relief = 2.5, Roughness = 0.9 };
        settings["Floor_Cobblestones"] =
            new Settings { Relief = 3.0, Roughness = 0.8, HasParallax = true, ParallaxStrength = 0.5, HasJoints = true };
        settings["Floor_Straw"] = new Settings { Relief = 2.0, Roughness = 0.95, RoughnessFromDarkness = 0.0 };
        settings["Stone_LichenGranite"] = new Settings { Relief = 2.5, Roughness = 0.8 };
        settings["Stone_Limestone"] = new Settings { Relief = 2.5, Roughness = 0.85 };
        settings["Wall_DirtyMarble"] = new Settings { Relief = 2.5, Roughness = 0.5, HasParallax = true, HasJoints = true };
        settings["Metal_RustyIron"] =
            new Settings { Relief = 2.0, Roughness = 0.55, RoughnessFromDarkness = 0.0, IsIronMetal = true };
        settings["Wood_WeatheredBoards"] = new Settings { Relief = 2.0, Roughness = 0.9 };
        settings["Cloth_Sackcloth"] = new Settings { Relief = 1.5, Roughness = 1.0, RoughnessFromDarkness = 0.0 };
        settings["Grave_Headstone"] = new Settings { Relief = 2.5, Roughness = 0.85 };

        // The outside of the chapel and the props of the courtyard (0.5). No parallax at all: the clean ashlar had it at
        // half depth, but its joints are too thin for MakeJointHeight, which took its dark stains for them, and every
        // stain became a pit, so the stones of the bridge and the upper walls swam; the normal map is enough. The
        // stained glass is smooth and shiny, its dark lead lines included.
        settings["Wall_SandstoneAshlar"] = new Settings { Relief = 2.0, Roughness = 0.8, HasJoints = true };
        // The weathered ashlar and the plinth without parallax: on the low outside walls, seen from close by and at a
        // slant, their deep joints swam too much (and they cost frames over large walls); the normal map is enough.
        settings["Wall_WeatheredAshlar"] = new Settings { Relief = 2.0, Roughness = 0.85, HasJoints = true };
        settings["Stone_DarkPlinth"] = new Settings { Relief = 2.0, Roughness = 0.85, HasJoints = true };
        settings["Door_Leaf"] = new Settings { Relief = 2.5, Roughness = 0.8 };
        settings["Door_Planks"] = new Settings { Relief = 2.0, Roughness = 0.85 };
        settings["Window_CorpseGlass"] = new Settings { Relief = 1.5, Roughness = 0.3, RoughnessFromDarkness = 0.0 };
        settings["Wood_Charred"] = new Settings { Relief = 3.0, Roughness = 0.95 };
        settings["Floor_AshEmbers"] = new Settings { Relief = 2.0, Roughness = 1.0, RoughnessFromDarkness = 0.0 };
        settings["Cloth_FadedCanvas"] = new Settings { Relief = 1.5, Roughness = 1.0, RoughnessFromDarkness = 0.0 };
        settings["Bark_DeadTree"] = new Settings { Relief = 3.0, Roughness = 0.95 };
        settings["Wood_DarkBeams"] = new Settings { Relief = 2.0, Roughness = 0.85 };
        settings["Floor_Rubble"] = new Settings { Relief = 3.0, Roughness = 0.9 };
        // The houses of the town (see Tools/TextureGenerator/HouseTextures.cs).
        settings["Wall_Logs"] = new Settings { Relief = 3.0, Roughness = 0.9 };
        settings["Wall_HalfTimber"] = new Settings { Relief = 2.5, Roughness = 0.9 };
        settings["Wall_Daub"] = new Settings { Relief = 2.5, Roughness = 0.95, RoughnessFromDarkness = 0.0 };
        settings["Roof_Thatch"] = new Settings { Relief = 2.5, Roughness = 1.0, RoughnessFromDarkness = 0.0 };
        settings["Roof_Slate"] = new Settings { Relief = 2.5, Roughness = 0.7 };
        settings["Window_House"] = new Settings { Relief = 1.5, HasOwnMetalRough = true };
        settings["Window_HouseCracked"] = new Settings { Relief = 1.5, HasOwnMetalRough = true };
        settings["Window_HouseBroken"] = new Settings { Relief = 1.5, HasOwnMetalRough = true };
        settings["Window_HouseLit"] = new Settings { Relief = 1.5, HasOwnMetalRough = true };
        settings["Shutter_Planks"] = new Settings { Relief = 2.0, Roughness = 0.9 };
        return settings;
    }

    static int Wrap(int value, int period) { int r = value % period; return r < 0 ? r + period : r; }
    static double Clamp01(double value) { return Math.Max(0.0, Math.Min(1.0, value)); }

    // The pixels of an image as ARGB numbers, read in one go (GetPixel per texel would be slow).
    static int[] ReadPixels(Bitmap bitmap)
    {
        var area = new Rectangle(0, 0, bitmap.Width, bitmap.Height);
        BitmapData data = bitmap.LockBits(area, ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
        var pixels = new int[bitmap.Width * bitmap.Height];
        System.Runtime.InteropServices.Marshal.Copy(data.Scan0, pixels, 0, pixels.Length);
        bitmap.UnlockBits(data);
        return pixels;
    }

    static void SavePixels(int[] pixels, int width, int height, string path)
    {
        using (var bitmap = new Bitmap(width, height, PixelFormat.Format32bppArgb))
        {
            BitmapData data = bitmap.LockBits(new Rectangle(0, 0, width, height), ImageLockMode.WriteOnly,
                                              PixelFormat.Format32bppArgb);
            System.Runtime.InteropServices.Marshal.Copy(pixels, 0, data.Scan0, pixels.Length);
            bitmap.UnlockBits(data);
            bitmap.Save(path, ImageFormat.Png);
        }
    }

    static int Pack(int alpha, int red, int green, int blue) { return (alpha << 24) | (red << 16) | (green << 8) | blue; }
    static int ToByte(double value) { return (int)Math.Round(Clamp01(value) * 255.0); }

    // Grows (grow = true) or shrinks a mask by one texel: a texel is in the grown mask if any of the 3 x 3 around it is,
    // in the shrunk one if all of them are. Wrapping around the edges, since the textures tile.
    static bool[] GrowOrShrink(bool[] mask, int width, int height, bool grow)
    {
        var result = new bool[mask.Length];
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++)
            {
                bool value = !grow;
                for (int dy = -1; dy <= 1; dy++)
                    for (int dx = -1; dx <= 1; dx++)
                    {
                        bool other = mask[Wrap(y + dy, height) * width + Wrap(x + dx, width)];
                        value = grow ? value || other : value && other;
                    }
                result[y * width + x] = value;
            }
        return result;
    }

    // Removes the pieces of a mask smaller than minimumSize texels: a piece is every texel reachable from another through
    // the 8 around it (wrapping).
    static void RemoveSmallPieces(bool[] mask, int width, int height, int minimumSize)
    {
        var isVisited = new bool[mask.Length];
        var piece = new List<int>();
        var queue = new Queue<int>();
        for (int start = 0; start < mask.Length; start++)
        {
            if (!mask[start] || isVisited[start])
                continue;

            // Every texel of the piece of start, found by spreading out from it (breadth-first search).
            piece.Clear();
            queue.Enqueue(start);
            isVisited[start] = true;
            while (queue.Count > 0)
            {
                int i = queue.Dequeue();
                piece.Add(i);
                int x = i % width, y = i / width;
                for (int dy = -1; dy <= 1; dy++)
                    for (int dx = -1; dx <= 1; dx++)
                    {
                        int next = Wrap(y + dy, height) * width + Wrap(x + dx, width);
                        if (mask[next] && !isVisited[next])
                        {
                            isVisited[next] = true;
                            queue.Enqueue(next);
                        }
                    }
            }
            if (piece.Count < minimumSize)
                foreach (int i in piece)
                    mask[i] = false;
        }
    }

    // The height of masonry from its joints (0..1, white high). A joint is a narrow line darker than what is around it,
    // so every texel is compared with the average of the square of JointContrastRadius around it: a large patch of moss is
    // as dark as its surroundings and is not taken, a joint is darker than the stones on both sides. The texels most
    // darker than their surroundings (settings.JointShare of them) are the joints, joined where moss in a joint breaks the
    // dark line (grown by a texel, then shrunk back) and without the small dark spots on the faces of the stones (a joint
    // runs along a whole stone, a spot of dirt is a few texels). Then the height of every texel is how far it is from the
    // nearest joint: 0 in the joint, rising smoothly to 1 at settings.JointBevel texels, flat beyond. A little of the
    // brightness is left on top (settings.SurfaceDetail). Without settings.FindsJointsByContrast the joints are simply
    // the darkest texels of sharpBrightness, the brightness before the blur.
    const int JointContrastRadius = 5;

    static double[] MakeJointHeight(double[] brightness, double[] sharpBrightness, int width, int height,
                                    Settings settings)
    {
        var contrast = (double[])sharpBrightness.Clone();
        if (settings.FindsJointsByContrast)
        {
            int squareSize = (2 * JointContrastRadius + 1) * (2 * JointContrastRadius + 1);
            for (int y = 0; y < height; y++)
                for (int x = 0; x < width; x++)
                {
                    double sum = 0;
                    for (int dy = -JointContrastRadius; dy <= JointContrastRadius; dy++)
                        for (int dx = -JointContrastRadius; dx <= JointContrastRadius; dx++)
                            sum += brightness[Wrap(y + dy, height) * width + Wrap(x + dx, width)];
                    contrast[y * width + x] = brightness[y * width + x] - sum / squareSize;
                }
        }

        var sorted = (double[])contrast.Clone();
        Array.Sort(sorted);
        double threshold = sorted[(int)(sorted.Length * settings.JointShare)];
        var joints = new bool[brightness.Length];
        for (int i = 0; i < joints.Length; i++)
            joints[i] = contrast[i] <= threshold;

        // Only moss breaks a joint; in clean stones the joining would fill the corners where a crack meets a joint.
        if (settings.FindsJointsByContrast)
            joints = GrowOrShrink(GrowOrShrink(joints, width, height, true), width, height, false);

        // Smaller than a stone's edge of 20 texels on a texture of 128 x 128.
        RemoveSmallPieces(joints, width, height, width * height / 800);

        int bevel = Math.Max(settings.JointBevel, 1);
        var result = new double[brightness.Length];
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++)
            {
                // The distance to the nearest joint within the bevel (farther is flat anyway).
                double nearest = bevel;
                for (int dy = -bevel; dy <= bevel; dy++)
                    for (int dx = -bevel; dx <= bevel; dx++)
                        if (joints[Wrap(y + dy, height) * width + Wrap(x + dx, width)])
                            nearest = Math.Min(nearest, Math.Sqrt(dx * dx + dy * dy));

                // Smoothstep: the edge of the stone leaves the joint and reaches the face without a kink at either end.
                double t = nearest / bevel;
                double edge = t * t * (3.0 - 2.0 * t);
                int i = y * width + x;
                result[i] = edge * (1.0 - settings.SurfaceDetail * (1.0 - brightness[i]));
            }
        return result;
    }

    // Makes the three maps of one color texture into outputDirectory.
    public static void Generate(string colorPath, string outputDirectory, Settings settings)
    {
        string name = Path.GetFileNameWithoutExtension(colorPath);
        int width, height;
        int[] color;
        using (var bitmap = new Bitmap(colorPath))
        {
            width = bitmap.Width;
            height = bitmap.Height;
            color = ReadPixels(bitmap);
        }

        // 1. Brightness, the same weights the eye gives red, green and blue. A transparent texel (the outside of a
        //    cutout) counts as a middle gray, so it does not make a cliff at the edge of the shape.
        var brightness = new double[width * height];
        var isOpaque = new bool[width * height];
        for (int i = 0; i < color.Length; i++)
        {
            int argb = color[i];
            int alpha = (argb >> 24) & 255, red = (argb >> 16) & 255, green = (argb >> 8) & 255, blue = argb & 255;
            isOpaque[i] = alpha >= 128;
            brightness[i] = isOpaque[i] ? (0.299 * red + 0.587 * green + 0.114 * blue) / 255.0 : 0.5;
        }

        // 2. The height: the brightness blurred over a small square (wrapping around the edges: the textures tile) and
        //    stretched so the darkest 2% are 0 and the brightest 2% are 1, whatever the colors of the texture.
        var blurred = new double[width * height];
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++)
            {
                double sum = 0;
                int count = 0;
                for (int dy = -settings.Blur; dy <= settings.Blur; dy++)
                    for (int dx = -settings.Blur; dx <= settings.Blur; dx++)
                    {
                        sum += brightness[Wrap(y + dy, height) * width + Wrap(x + dx, width)];
                        count++;
                    }
                blurred[y * width + x] = sum / count;
            }
        var sorted = (double[])blurred.Clone();
        Array.Sort(sorted);
        double low = sorted[(int)(sorted.Length * 0.02)], high = sorted[(int)(sorted.Length * 0.98)];
        double range = Math.Max(high - low, 1e-6);
        var heightMap = new double[width * height];
        for (int i = 0; i < heightMap.Length; i++)
            heightMap[i] = Clamp01((blurred[i] - low) / range);

        // 3. The normals: the slope of the height along x and along y (central differences, wrapping), times the relief.
        //    A surface rising to the right faces left: the normal leans against the slope. y of the texture grows UP
        //    (OpenGL), while the rows of the image grow down, so the slope up is the row above minus the row below.
        // The height parallax follows: the brightness itself, or for masonry the joints (see MakeJointHeight). The normals
        // keep the brightness: the small bumps of moss and grain catch the light without the eye walking into them.
        double[] parallaxHeight = settings.HasJoints ? MakeJointHeight(heightMap, brightness, width, height, settings)
                                                     : heightMap;

        var normals = new int[width * height];
        var heights = new int[width * height];
        var metalRough = new int[width * height];
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++)
            {
                int i = y * width + x;
                double right = heightMap[y * width + Wrap(x + 1, width)], left = heightMap[y * width + Wrap(x - 1, width)];
                double above = heightMap[Wrap(y - 1, height) * width + x], below = heightMap[Wrap(y + 1, height) * width + x];
                double slopeRight = (right - left) * 0.5, slopeUp = (above - below) * 0.5;
                double nx = -slopeRight * settings.Relief, ny = -slopeUp * settings.Relief, nz = 1.0;
                double length = Math.Sqrt(nx * nx + ny * ny + nz * nz);
                nx /= length; ny /= length; nz /= length;

                // A transparent texel is cut out by the shader anyway: flat.
                if (!isOpaque[i]) { nx = 0; ny = 0; nz = 1; }
                normals[i] = Pack(255, ToByte(nx * 0.5 + 0.5), ToByte(ny * 0.5 + 0.5), ToByte(nz * 0.5 + 0.5));

                // White stays the surface; black rises to 1 - strength.
                int level = ToByte(1.0 - settings.ParallaxStrength * (1.0 - parallaxHeight[i]));
                heights[i] = Pack(255, level, level, level);

                // 4. Roughness from the settings, rougher or smoother where it is dark; metalness only for iron.
                double darkness = 1.0 - heightMap[i];
                double roughness = Clamp01(settings.Roughness + settings.RoughnessFromDarkness * (darkness - 0.5) * 2.0);
                double metalness = 0.0;
                if (settings.IsIronMetal)
                {
                    int argb = color[i];
                    int red = (argb >> 16) & 255, green = (argb >> 8) & 255, blue = argb & 255;
                    int max = Math.Max(red, Math.Max(green, blue)), min = Math.Min(red, Math.Min(green, blue));
                    double saturation = max == 0 ? 0.0 : (max - min) / (double)max;

                    // Dull dark iron (saturation below 0.45: most of the band) is metal and fairly smooth; the bright brown
                    // and orange of rust (0.5 and more) is not metal and rough.
                    bool isIron = saturation < 0.45;
                    metalness = isIron ? 1.0 : 0.0;
                    roughness = isIron ? 0.45 : 0.85;
                }

                // Red is left at 1: glTF keeps the occlusion of light there, which the game does not read.
                metalRough[i] = Pack(255, 255, ToByte(roughness), ToByte(metalness));
            }

        Directory.CreateDirectory(outputDirectory);
        SavePixels(normals, width, height, Path.Combine(outputDirectory, name + "_Normal.png"));
        if (!settings.HasOwnMetalRough)
            SavePixels(metalRough, width, height, Path.Combine(outputDirectory, name + "_MetalRough.png"));
        if (settings.HasParallax)
            SavePixels(heights, width, height, Path.Combine(outputDirectory, name + "_Height.png"));
    }

    // Makes the maps of every texture of a folder that has settings.
    public static void GenerateAll(string colorDirectory, string outputDirectory, Dictionary<string, Settings> settings)
    {
        foreach (var entry in settings)
        {
            string colorPath = Path.Combine(colorDirectory, entry.Key + ".png");
            if (!File.Exists(colorPath))
                throw new FileNotFoundException("No color texture for the settings of " + entry.Key, colorPath);
            Generate(colorPath, outputDirectory, entry.Value);
        }
    }
}
