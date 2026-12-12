using System;
using System.Collections.Generic;
using System.Globalization;

// The reflection probes of the chapel and the town (env_reflection, see Renderer::ReflectionProbes): points from which the
// game sees the world once into cube maps, so metal and wet stone reflect it. Each stands in the middle of a room or an
// open place at about eye height, with the box of that place: a surface inside the box reflects its probe, corrected to
// where the walls of the box are. The boxes of the open places reach high up, as their "ceiling" is the sky.
//
//      +---------------------- box of the island ----------------------+
//      |   +-- nave --+--apse--+        +---- graveyard ----+           |
//      |   |    (+)   |  (+)   |        |        (+)         |           |
//      |   +----------+--------+        +--------------------+           |
//      |   +---- courtyard ----+                                         |
//      |   |        (+)        |                                         |
//      +---+-------------------+-----------------------------------------+
//                    bridge
//          +-------- square --------+          (+) the open air over the lake: no box,
//          |           (+)          |              for everything no box holds
//          +------------------------+
//
// A surface takes the smallest box it lies in, so the boxes may nest (the nave inside the island).
public static class Reflections
{
    // The places with a probe: { x0, y0, z0, x1, y1, z1 } of the box (map units), and the probe at its middle, EyeHeight
    // over the bottom of the box; or where the probe stands, if the middle is no good, as { x, y } after the box.
    const double EyeHeight = 96;
    static readonly double[][] Boxes = {
        // The nave and the apse behind it (inside the walls of ChapelShell: 768 x 1280, the apse x 192..576 up to 1536),
        // up to the roof.
        new double[] { 0, 0, 0, 768, 1280, 448 },
        new double[] { 192, 1280, 0, 576, 1536, 448 },
        // The courtyard south of the chapel (Courtyard.cs: x -320..960, y -704..-176), the graveyard east of it, and the
        // whole island around them.
        new double[] { -320, -704, -48, 960, -176, 1024 },
        new double[] { 816, -16, -48, 1440, 1888, 1024 },
        // The middle of the island is inside the chapel: its probe stands on the path west of it.
        new double[] { -320, -704, -48, 1440, 1888, 1024, -160, 600 },
        // The square of the battle (Terrain.Square, in meters: x -12..37, y -101..-61).
        new double[] { -384, -3232, -48, 1184, -1952, 1024 },
    };

    // The probe of the open air: over the water west of the island, a little above it.
    static readonly double[] OpenAir = { -1600, 640, -32 };

    public static void Run(string mapPath)
    {
        List<Dictionary<string, string>> entities = new List<Dictionary<string, string>>();
        foreach (double[] b in Boxes)
        {
            double x = b.Length > 6 ? b[6] : (b[0] + b[3]) / 2, y = b.Length > 6 ? b[7] : (b[1] + b[4]) / 2;
            double z = b[2] + EyeHeight;
            entities.Add(new Dictionary<string, string> {
                { "classname", "env_reflection" },
                { "origin", Format(x, y, z) },
                { "box", Format(b[0], b[1], b[2]) + " " + Format(b[3], b[4], b[5]) },
            });
        }
        entities.Add(new Dictionary<string, string> {
            { "classname", "env_reflection" },
            { "origin", Format(OpenAir[0], OpenAir[1], OpenAir[2]) },
        });
        LevelBuilder.WriteLayer(mapPath, "Reflection probes", new List<LevelBuilder.Brush>(), null, entities, null);
        Console.WriteLine("Reflection probes: " + entities.Count + " (" + Boxes.Length + " with a box)");
    }

    static string Format(double x, double y, double z)
    {
        return string.Format(CultureInfo.InvariantCulture, "{0} {1} {2}", x, y, z);
    }
}
