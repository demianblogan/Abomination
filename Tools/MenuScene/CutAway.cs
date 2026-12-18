using System;
using System.Collections.Generic;

// What the scene of the menu leaves out even when rays keep it (see MenuScene.cs, Visibility.cs): the rays to the sun
// and to the sky keep things the camera never sees, and through the open door and the windows some of the chapel is seen.
// The author chose to leave out all of it, so the scene loads as fast as it can:
//   - the lake (its water and its bed) and its shores with the piers;
//   - the bridge and the land beyond it: everything south of the gate of the island; the gate and its fence stay;
//   - the inside of the chapel: the nave and the apse, with their props, lamps and candles;
//   - everything behind the apse, and the graveyard, but its fence with the gate and the mausoleum, which stay always.
// The measures are those of Tools/LevelBuilder (Courtyard.cs, ChapelShell.cs), in map units. The brushes of the sky stay
// wherever they reach: the sky is seen everywhere.
public static partial class MenuScene
{
    // The south edge of the island, where the gate stands (Courtyard.IslandSouth). A brush reaching more than half a meter
    // further south is the bridge, or beyond it; the posts and leaves of the gate and the parapet reach less.
    const double IslandSouth = -704, GateDepth = 16;

    // The island (Courtyard.IslandLeft .. IslandRight, IslandSouth .. IslandNorth). Below the ground of the island
    // (z -48), the water and the bed of the lake are all outside it.
    const double IslandLeft = -320, IslandRight = 1440, IslandNorth = 1888, BelowIsland = -96;

    // The inside of the chapel (ChapelShell): the nave x 0..768, y 0..1280, the apse x 192..576 up to y 1536, from below
    // the floor up to the ridge of the roof (its trusses hang inside).
    const double InsideBottom = -96, InsideTop = 608;

    // The outside of the north wall of the apse: everything wholly north of it is behind the chapel.
    const double BehindApse = 1568;

    // Layers left out whole, by their names in TrenchBroom.
    static readonly string[] LayersLeftOut = { "Chapel interior", "Graveyard", "Shores" };

    // Classes of entities left out whole: the water of the lake.
    static readonly string[] ClassesLeftOut = { "func_water" };

    // What of the graveyard stays (Graveyard.cs): the fence along y -16 from the chapel to the east parapet with its gate,
    // whose open leaves reach some 40 units north of it; the mausoleum (x 1184..1376, y 1632..1824), with its steps and
    // the lamps at its door.
    const double FenceSouth = -48, FenceNorth = 64, FenceWest = 800, FenceEast = 1440;
    const double MausoleumLeft = 1152, MausoleumRight = 1408, MausoleumSouth = 1584, MausoleumNorth = 1856;

    // Whether a brush or a point (a box of no size) is one of the parts that always stay.
    static bool IsAlwaysKept(Box box)
    {
        bool isFence = box.Min.X >= FenceWest && box.Max.X <= FenceEast && box.Min.Y >= FenceSouth &&
                       box.Max.Y <= FenceNorth;
        bool isMausoleum = box.Min.X >= MausoleumLeft && box.Max.X <= MausoleumRight && box.Min.Y >= MausoleumSouth &&
                           box.Max.Y <= MausoleumNorth;
        return isFence || isMausoleum;
    }

    static bool IsLeftOut(Box box, string layerName, bool isSky)
    {
        if (isSky || IsAlwaysKept(box))
            return false;
        if (Array.IndexOf(LayersLeftOut, layerName) >= 0)
            return true;

        bool isBeyondGate = box.Min.Y < IslandSouth - GateDepth;
        bool isLakeBed = box.Max.Z <= BelowIsland &&
                         (box.Max.X < IslandLeft || box.Min.X > IslandRight || box.Max.Y < IslandSouth ||
                          box.Min.Y > IslandNorth);
        bool isBehindApse = box.Min.Y > BehindApse;
        return isBeyondGate || isLakeBed || isBehindApse || IsInsideChapel(box);
    }

    static bool IsInsideChapel(Box box)
    {
        if (box.Min.Z < InsideBottom || box.Max.Z > InsideTop)
            return false;
        bool isInNave = box.Min.X >= 0 && box.Max.X <= 768 && box.Min.Y >= 0 && box.Max.Y <= 1280;
        bool isInApse = box.Min.X >= 192 && box.Max.X <= 576 && box.Min.Y >= 1280 && box.Max.Y <= 1536;
        return isInNave || isInApse;
    }

    // The name of the layer of every entity: a layer is a func_group with "_tb_type" "_tb_layer" and its "_tb_id"; the
    // entities in it (and groups) name it by "_tb_layer". Entities in no layer are in the default one: "".
    static string FindLayerName(Entity entity, Dictionary<string, string> layerNames)
    {
        if (entity.Get("_tb_type") == "_tb_layer")
            return entity.Get("_tb_name") ?? "";
        string id = entity.Get("_tb_layer");
        string name;
        return id != null && layerNames.TryGetValue(id, out name) ? name : "";
    }

    static Dictionary<string, string> FindLayerNames(List<Entity> entities)
    {
        var names = new Dictionary<string, string>();
        foreach (Entity entity in entities)
            if (entity.Get("_tb_type") == "_tb_layer" && entity.Get("_tb_id") != null)
                names[entity.Get("_tb_id")] = entity.Get("_tb_name") ?? "";
        return names;
    }
}
