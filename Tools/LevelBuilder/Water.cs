using System;
using System.Collections.Generic;

// The water of the lake and the rivers (see Renderer::DrawWater): a flat surface at Terrain.Water wherever the ground
// lies below it. Squares of Cell units over the whole ground, every one whose ground dips under the water anywhere (its
// corners or its middle), merged into runs along x; each run a thin brush whose top is water and whose other faces are
// nodraw. Under the shores the surface goes on below the ground, which hides it: the shoreline is where they meet.
//
// The brushes are one func_water entity, not part of the world: water is not solid (the shores are closed by clip
// instead), throws no shadow and takes no room in the lightmap.
public static class Water
{
    const string WaterTexture = "Episode1/Water";
    const string NoDraw = "Common/NoDraw";
    const double Cell = 256, Thickness = 32;

    public static void Run(string mapPath)
    {
        LevelBuilder.TextureChooser texture = n => n.Z > 0.5 ? WaterTexture : NoDraw;
        LevelBuilder.BrushEntity water = new LevelBuilder.BrushEntity();
        water.Properties["classname"] = "func_water";
        int cells = 0;
        for (double y = Terrain.South; y < Terrain.North; y += Cell)
        {
            double runStart = double.NaN;
            for (double x = Terrain.Left; x <= Terrain.Right; x += Cell)
            {
                bool isWater = x < Terrain.Right && IsUnderWater(x, y);
                if (isWater) cells++;
                if (isWater && double.IsNaN(runStart)) runStart = x;
                if (!isWater && !double.IsNaN(runStart))
                {
                    water.Brushes.Add(LevelBuilder.Box(runStart, y, Terrain.Water - Thickness, x, y + Cell, Terrain.Water,
                                                       texture));
                    runStart = double.NaN;
                }
            }
        }
        LevelBuilder.WriteLayer(mapPath, "Water", new List<LevelBuilder.Brush>(), null, null, null, null, null,
                                new List<LevelBuilder.BrushEntity> { water });
        Console.WriteLine("Water: " + cells + " squares of " + Cell + " units in " + water.Brushes.Count + " brushes");
    }

    // Whether the ground of the square at (x, y) dips under the water anywhere: its four corners and its middle.
    static bool IsUnderWater(double x, double y)
    {
        double[][] points = {
            new double[] { x, y }, new double[] { x + Cell, y }, new double[] { x, y + Cell },
            new double[] { x + Cell, y + Cell }, new double[] { x + Cell / 2, y + Cell / 2 } };
        foreach (double[] p in points)
            if (Terrain.MeshHeight(p[0], p[1]) < Terrain.Water - 1) return true;
        return false;
    }
}
