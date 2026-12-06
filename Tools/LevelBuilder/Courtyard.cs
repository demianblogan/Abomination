using System;
using System.Collections.Generic;

// The courtyard of the chapel of Chapel.map (see Build/Plans/Courtyard.png and ChapelExpansion.html, and DESIGN.md): the
// chapel stands on an island of stone in the water. The player starts on a wooden dock, walks a bridge to an open gate
// in a low parapet and a path of wet flagstones to the steps of the door. The island reaches around the chapel: a
// graveyard east of it and behind its apse, a narrow path along its west wall. Wooden houses stand over the water around
// it; the sky closes everything. The things standing in the courtyard (a gallows, graves, dead trees, a plague cart...)
// come later; their places are in DESIGN.md.
public static class Courtyard
{
    // The masonry of the island and the bridge: the mossy blocks of the chapel without parallax (the material of the
    // pillars, see MaterialMaps): these walls are long and mostly seen along them, at a grazing angle, where parallax
    // makes the joints swim.
    const string Blocks = "Episode1/Pillar_MossyBlocks";
    const string MossyFlagstone = "Episode1/Floor_MossyFlagstone";
    const string WetFlagstone = "Episode1/Floor_WetFlagstone";
    const string Mud = "Episode1/Floor_Mud";
    const string DeadGrass = "Episode1/Floor_DeadGrass";
    const string Gravel = "Episode1/Floor_Gravel";
    const string GraveEarth = "Episode1/Floor_GraveEarth";
    const string IronBand = "Episode1/Trim_IronBand";
    const string Planks = "Episode1/Wall_RottenPlanks";
    const string Floorboards = "Episode1/Floor_RottenPlanks";
    const string Shingles = "Episode1/Roof_Shingles";
    const string Clip = "Common/Clip";
    const string Sky = "Common/Sky";
    const string RustyIron = "Episode1/Metal_RustyIron";
    const string Sandstone = "Episode1/Wall_SandstoneAshlar";
    const string Weathered = "Episode1/Wall_WeatheredAshlar";
    const string DarkPlinth = "Episode1/Stone_DarkPlinth";
    const string DarkBeams = "Episode1/Wood_DarkBeams";
    const string DoorPlanks = "Episode1/Door_Planks";
    const string Charred = "Episode1/Wood_Charred";

    // The island: its ground (z -48, the outside of the chapel), its edges, the water around it, the box of the sky.
    // The island is the courtyard south of the chapel (x IslandLeft..CourtyardRight, y IslandSouth..StepsSouth) and
    // everything north of it, wider to the east (x IslandLeft..IslandRight, y StepsSouth..IslandNorth): an L seen from
    // above, 55 x 81 m.
    const double Ground = -48, IslandLeft = -320, CourtyardRight = 960, IslandRight = 1440, IslandSouth = -704,
                 IslandNorth = 1888;
    const double Water = -128, SkyLeft = -1696, SkyRight = 2656, SkySouth = -2400, SkyNorth = 3104, SkyBottom = -192,
                 SkyTop = 1024;

    // The path from the gate to the steps (6 m, as wide as the steps), and the steps.
    const double PathLeft = 288, PathRight = 480, StepsLeft = 288, StepsRight = 480, StepsSouth = -176;

    // The ground around the chapel (x ApronLeft..ApronRight, up to ApronNorth).
    const double ApronLeft = -96, ApronRight = 832, ApronNorth = 1600;
    // The stair house of the crypt against the east wall of the chapel (see ChapelShell.AddCryptStair): its pit goes
    // down to z -160, so the ground, the base of the island and the bed of the lake are all left out where it stands.
    const double StairLeft = 800, StairRight = 992, StairSouth = 480, StairNorth = 800;

    // The bridge from the dock to the gate (its deck as wide as the path), and the dock where the player starts. The
    // water (the bed of mud for now) lies 2.5 m below the island, so the arches of the bridge have room over it.
    const double CausewaySouth = -1216, DockLeft = 192, DockRight = 576, DockSouth = -1344;

    public static List<LevelBuilder.Brush> Build()
    {
        List<LevelBuilder.Brush> brushes = new List<LevelBuilder.Brush>();
        LevelBuilder.TextureChooser blocks = LevelBuilder.All(Blocks), planks = LevelBuilder.All(Planks);
        LevelBuilder.TextureChooser iron = LevelBuilder.All(IronBand), sky = LevelBuilder.All(Sky);
        Func<string, LevelBuilder.TextureChooser> topOf = top => (n => n.Z > 0.5 ? top : Blocks);
        Action<double, double, double, double, string> ground = (x0, y0, x1, y1, top) =>
            brushes.Add(LevelBuilder.Box(x0, y0, Ground - 16, x1, y1, Ground, topOf(top)));

        // The box of the sky: six slabs around everything, closing the level, so nothing leads into the void.
        brushes.Add(LevelBuilder.Box(SkyLeft, SkySouth, SkyBottom, SkyRight, SkyNorth, SkyBottom + 32, sky));
        brushes.Add(LevelBuilder.Box(SkyLeft, SkySouth, SkyTop - 32, SkyRight, SkyNorth, SkyTop, sky));
        brushes.Add(LevelBuilder.Box(SkyLeft, SkySouth, SkyBottom, SkyLeft + 32, SkyNorth, SkyTop, sky));
        brushes.Add(LevelBuilder.Box(SkyRight - 32, SkySouth, SkyBottom, SkyRight, SkyNorth, SkyTop, sky));
        brushes.Add(LevelBuilder.Box(SkyLeft, SkySouth, SkyBottom, SkyRight, SkySouth + 32, SkyTop, sky));
        brushes.Add(LevelBuilder.Box(SkyLeft, SkyNorth - 32, SkyBottom, SkyRight, SkyNorth, SkyTop, sky));

        // Adds a box from z0 to z1 over x0..x1, y0..y1 with the rectangle of the stair house left out: four boxes round
        // it (south and north across the whole width, west and east between them). Only for boxes reaching all round it.
        Action<double, double, double, double, double, double, LevelBuilder.TextureChooser> aroundStair =
            (x0, y0, x1, y1, z0, z1, texture) =>
            {
                brushes.Add(LevelBuilder.Box(x0, y0, z0, x1, StairSouth, z1, texture));
                brushes.Add(LevelBuilder.Box(x0, StairNorth, z0, x1, y1, z1, texture));
                brushes.Add(LevelBuilder.Box(x0, StairSouth, z0, StairLeft, StairNorth, z1, texture));
                brushes.Add(LevelBuilder.Box(StairRight, StairSouth, z0, x1, StairNorth, z1, texture));
            };

        // The water: for now a bed of dark mud a step below the island (water and its reflections come in their branch);
        // none under the stair house of the crypt, whose pit reaches below it.
        aroundStair(SkyLeft + 32, SkySouth + 32, SkyRight - 32, SkyNorth - 32, SkyBottom + 32, Water, topOf(Mud));

        // The island: a base of stone in two boxes (the courtyard and the part north of it), and its top in pieces that
        // never overlap (each a slab of its own ground; the base not under the stair house). Not mud: mud is the bed of the
        // lake, the island must not look like water.
        brushes.Add(LevelBuilder.Box(IslandLeft, IslandSouth, Water - 32, CourtyardRight, StepsSouth, Ground - 16, blocks));
        aroundStair(IslandLeft, StepsSouth, IslandRight, IslandNorth, Water - 32, Ground - 16, blocks);

        // The courtyard: the path of wet flagstones from the gate to the steps, dead grass everywhere else.
        ground(PathLeft, IslandSouth, PathRight, StepsSouth, WetFlagstone);
        ground(IslandLeft, IslandSouth, PathLeft, StepsSouth, DeadGrass);
        ground(PathRight, IslandSouth, CourtyardRight, StepsSouth, DeadGrass);

        // North of the courtyard. The pieces never overlap: two tops at the same height would flicker.
        //   - Open, along the front of the chapel: the west path of gravel up to the fence across it (y -150, see
        //     Props.cs), dead grass before the chapel and the bell tower on both sides of the steps (the steps stand on
        //     the path of wet flagstones, x 288..480, up to the landing at the door), mossy flagstones in a strip along
        //     the east wall
        //     (x 800..832) up to the fence behind the apse (y 1312), except where the stair house of the crypt stands
        //     (x 800..992, y 480..800, see ChapelShell.AddCryptStair): no ground there, or it would run through its pit.
        //   - The graveyard (see Graveyard.cs): dead grass south of its fence, grave earth inside (round the stair
        //     house), the alley of gravel from the gate north, and the path of gravel from the side door to the alley.
        //   - Closed, behind the fences (the strip west of the chapel and everything behind the apse west of the locked
        //     gate, x 1008): grave earth (under the chapel too), and a path of gravel 1.5 m wide from the locked gate
        //     (y 1608..1696) west behind the apse (y 1624..1672) to the old graves west of it (x pathEnd): it leads
        //     nowhere else, as nothing opens at the other end of the closed part.
        double fenceY = -16, alleyLeft = 1056, alleyRight = 1152, sidePathSouth = 864, sidePathNorth = 992;
        double westFence = -150, apseFence = 1312, lockedGate = 1008;
        double pathEnd = -96, pathSouth = 1624, pathNorth = 1672;
        ground(IslandLeft, StepsSouth, ApronLeft, westFence, Gravel);
        ground(ApronLeft, StepsSouth, StepsLeft, -32, DeadGrass);
        ground(StepsRight, StepsSouth, ApronRight, -32, DeadGrass);
        ground(800, -32, ApronRight, StairSouth, MossyFlagstone);
        ground(800, StairNorth, ApronRight, apseFence, MossyFlagstone);
        ground(alleyLeft, StepsSouth, alleyRight, ApronNorth, Gravel);
        ground(ApronRight, StepsSouth, alleyLeft, fenceY, DeadGrass);
        ground(alleyRight, StepsSouth, IslandRight, fenceY, DeadGrass);
        ground(ApronRight, fenceY, alleyLeft, StairSouth, GraveEarth);
        ground(StairRight, StairSouth, alleyLeft, StairNorth, GraveEarth);
        ground(ApronRight, StairNorth, alleyLeft, sidePathSouth, GraveEarth);
        ground(ApronRight, sidePathSouth, alleyLeft, sidePathNorth, Gravel);
        ground(ApronRight, sidePathNorth, alleyLeft, ApronNorth, GraveEarth);
        ground(alleyRight, fenceY, IslandRight, ApronNorth, GraveEarth);

        // The closed part: earth along the strip west of the chapel, under the chapel and behind the apse, then north
        // of y 1600 earth round the path behind the apse.
        ground(IslandLeft, westFence, ApronLeft, ApronNorth, GraveEarth);
        ground(ApronLeft, -32, 800, ApronNorth, GraveEarth);
        ground(800, apseFence, ApronRight, ApronNorth, GraveEarth);
        ground(IslandLeft, ApronNorth, pathEnd, IslandNorth, GraveEarth);
        ground(pathEnd, ApronNorth, lockedGate, pathSouth, GraveEarth);
        ground(pathEnd, pathSouth, lockedGate, pathNorth, Gravel);
        ground(pathEnd, pathNorth, lockedGate, IslandNorth, GraveEarth);

        // East of the locked gate, open: the loop of gravel from the gate into the alley, the square of the mausoleum in
        // grave earth, dead grass north of it all, grave earth under the end of the row of graves along the north
        // parapet.
        double loopNorth = ApronNorth + 96, northRowSouth = 1768, northRowNorth = 1848;
        ground(lockedGate, ApronNorth, alleyRight, loopNorth, Gravel);
        ground(alleyRight, ApronNorth, IslandRight, loopNorth, GraveEarth);
        ground(lockedGate, loopNorth, IslandRight, northRowSouth, DeadGrass);
        ground(lockedGate, northRowSouth, 1136, northRowNorth, GraveEarth);
        ground(1136, northRowSouth, IslandRight, northRowNorth, DeadGrass);
        ground(lockedGate, northRowNorth, IslandRight, IslandNorth, DeadGrass);

        // The bridge from the dock to the gate (x 264..504, y CausewaySouth..IslandSouth), of the blocks of the island:
        //   - four arches across it, so the water passes under: flat and stepped as the doors of the chapel, 80 wide,
        //     straight up from below the bed (Water - 32) to z -104, then three steps of 8, each closing 10 more on both
        //     sides (20 wide at the top, z -80); the body is cut into layers at those heights and every layer into the
        //     pieces between the arches (as ChapelShell.AddWall cuts a wall);
        //   - three piers 32 long between them, each with a cutwater on both sides (a triangle pointing 24 out, up to the
        //     springing), and two abutments 48 long at the ends;
        //   - a string course of sandstone at the level of the deck (z -72..-64, 4 out); on it the wet flagstones of the
        //     path and on both sides a low parapet with posts and chains (see AddParapet), its last posts 4 short of the
        //     iron posts of the gate.
        double bridgeLeft = PathLeft - 24, bridgeRight = PathRight + 24, deckBottom = -72;
        double[] arches = { CausewaySouth + 48, CausewaySouth + 160, CausewaySouth + 272, CausewaySouth + 384 };
        double[] archLevels = { Water - 32, -104, -96, -88, -80, deckBottom };
        for (int l = 0; l + 1 < archLevels.Length; l++)
        {
            // Layer l: 0 is straight up to the springing, 1..3 the steps (10 more closed on each side per step), 4 above
            // the arches (closed).
            double start = CausewaySouth;
            if (l < 4)
                foreach (double arch in arches)
                {
                    brushes.Add(LevelBuilder.Box(bridgeLeft, start, archLevels[l], bridgeRight, arch + 10 * l,
                                                 archLevels[l + 1], blocks));
                    start = arch + 80 - 10 * l;
                }
            brushes.Add(LevelBuilder.Box(bridgeLeft, start, archLevels[l], bridgeRight, IslandSouth, archLevels[l + 1],
                                         blocks));
        }
        for (int k = 0; k + 1 < arches.Length; k++)
        {
            double pier = arches[k] + 80;
            brushes.Add(LevelBuilder.Prism('z', new double[] { bridgeLeft, pier, bridgeLeft, pier + 32, bridgeLeft - 24,
                                                               pier + 16 }, Water - 32, -104, blocks));
            brushes.Add(LevelBuilder.Prism('z', new double[] { bridgeRight, pier, bridgeRight, pier + 32, bridgeRight + 24,
                                                               pier + 16 }, Water - 32, -104, blocks));
        }
        brushes.Add(LevelBuilder.Box(bridgeLeft - 4, CausewaySouth, deckBottom, bridgeRight + 4, IslandSouth, Ground - 16,
                                     LevelBuilder.All(Sandstone)));
        ground(PathLeft, CausewaySouth, PathRight, IslandSouth, WetFlagstone);
        foreach (double middle in new double[] { PathLeft - 8, PathRight + 8 })
            AddParapet(brushes, false, middle, CausewaySouth + 24, IslandSouth - 34, 8, Ground - 16, true, true, 22, 22);

        // The dock: floorboards on four thick piles, level with the bridge.
        brushes.Add(LevelBuilder.Box(DockLeft, DockSouth, Ground - 16, DockRight, CausewaySouth, Ground,
                                     n => n.Z > 0.5 ? Floorboards : Planks));
        foreach (double x in new double[] { DockLeft + 8, DockRight - 32 })
            foreach (double y in new double[] { DockSouth + 8, CausewaySouth - 32 })
                brushes.Add(LevelBuilder.Box(x, y, Water - 32, x + 24, y + 24, Ground - 16, planks));

        // The steps up to the door: a landing level with the floor of the chapel (z 0), and two steps of 16 down to the
        // ground; the landing reaches into the gap of the plinth in the doorway. A ramp of clip over them, so characters
        // walk up smoothly (see World::IsClipBrush).
        brushes.Add(LevelBuilder.Box(StepsLeft, -112, Ground, StepsRight, -48, 0, topOf(WetFlagstone)));
        brushes.Add(LevelBuilder.Box(320, -48, Ground, 448, -32, 0, topOf(WetFlagstone)));
        brushes.Add(LevelBuilder.Box(StepsLeft, -144, Ground, StepsRight, -112, -16, topOf(WetFlagstone)));
        brushes.Add(LevelBuilder.Box(StepsLeft, StepsSouth, Ground, StepsRight, -144, -32, topOf(WetFlagstone)));
        brushes.Add(LevelBuilder.Prism('x', new double[] { StepsSouth, Ground, -112, 0, -48, 0, -48, Ground },
                                       StepsLeft, StepsRight, LevelBuilder.All(Clip)));

        // The parapet: a low wall along the edges of the island, open at the gate, with posts and chains (see
        // AddParapet). The island is an L, so the parapet has seven sides (the south one in two, on both sides of the
        // gate): the south, the east of the courtyard, the step east along the south of the graveyard, the east, the
        // north and the west. Each runs along the middle line of the wall (16 in from the edge) from corner to corner; a
        // corner post is drawn by one side only. At the gate the wall runs into the iron posts (16 thick along x).
        double south = IslandSouth + 16, west = IslandLeft + 16, north = IslandNorth - 16, east = IslandRight - 16;
        double courtyardEast = CourtyardRight - 16, step = StepsSouth + 16;
        AddParapet(brushes, true, south, west, PathLeft, 16, Ground, true, false, 22, 8);
        AddParapet(brushes, true, south, PathRight, courtyardEast, 16, Ground, false, true, 8, 22);
        AddParapet(brushes, false, courtyardEast, south, step, 16, Ground, false, true, 22, 22);
        AddParapet(brushes, true, step, courtyardEast, east, 16, Ground, false, true, 22, 22);
        AddParapet(brushes, false, east, step, north, 16, Ground, false, true, 22, 22);
        AddParapet(brushes, true, north, west, east, 16, Ground, true, false, 22, 22);
        AddParapet(brushes, false, west, south, north, 16, Ground, false, false, 22, 22);

        // The gate: two rusty iron posts (4 m) and its two leaves standing open, bars between rails; closed, the two leaves
        // would meet in the middle of the passage.
        brushes.Add(LevelBuilder.Box(PathLeft - 8, IslandSouth - 8, Ground, PathLeft + 8, IslandSouth + 40, Ground + 128, iron));
        brushes.Add(LevelBuilder.Box(PathRight - 8, IslandSouth - 8, Ground, PathRight + 8, IslandSouth + 40, Ground + 128, iron));
        foreach (double x in new double[] { PathLeft + 8, PathRight - 12 })
        {
            double y0 = IslandSouth + 40, y1 = y0 + (PathRight - PathLeft - 16) / 2;
            brushes.Add(LevelBuilder.Box(x, y0, Ground + 8, x + 4, y1, Ground + 12, iron));
            brushes.Add(LevelBuilder.Box(x, y0, Ground + 92, x + 4, y1, Ground + 96, iron));
            for (double y = y0; y <= y1 - 4; y += 12)
                brushes.Add(LevelBuilder.Box(x, y, Ground, x + 4, y + 4, Ground + 108, iron));
        }

        // Wooden houses of the village over the water along the shores of the lake, 25-35 m from the island, all facing
        // it: two storeys of planks (about as high as wide) on a footing of dark stone at the water, posts at the corners
        // and a band between the storeys of dark beams, windows with shutters (the openings dark: charred wood) and a
        // door in the front, a roof of shingles with its ridge along the front. Behind the dock the lake stays open.
        // { middle x, middle y, width of the front, height of the walls above the water, facing (see AddHouse) }: the
        // rows to the west (facing east), the east (facing west), the north (facing south) and the south (facing north).
        foreach (double[] house in new double[][] {
                     new double[] { -1344, -1248, 224, 320, 0 }, new double[] { -1312, -480, 256, 288, 0 },
                     new double[] { -1360, 384, 224, 352, 0 }, new double[] { -1312, 1184, 256, 320, 0 },
                     new double[] { -1344, 1984, 224, 288, 0 }, new double[] { 2272, -1120, 256, 288, 2 },
                     new double[] { 2288, -160, 224, 320, 2 }, new double[] { 2272, 768, 256, 352, 2 },
                     new double[] { 2304, 1632, 224, 288, 2 }, new double[] { 2272, 2432, 256, 320, 2 },
                     new double[] { -544, 2784, 256, 320, 3 }, new double[] { 320, 2816, 224, 352, 3 },
                     new double[] { 1120, 2792, 256, 288, 3 }, new double[] { 1792, 2816, 224, 320, 3 },
                     new double[] { -416, -2032, 256, 288, 1 }, new double[] { 1184, -2064, 224, 352, 1 },
                     new double[] { 1696, -2032, 256, 320, 1 } })
            AddHouse(brushes, house[0], house[1], house[2], house[3], (int)house[4]);

        return brushes;
    }

    // One side of a parapet: a low wall along x (alongX) or y, its middle line at middle across, half thick on each side
    // of it, from a0 to a1 along, standing on bottom (the ground, or the deck of the bridge); posts along it and chains
    // hanging between them. From the bottom up:
    //   - the wall: a plinth of dark stone 4 out on both sides up to 8 above the ground, the weathered ashlar of the
    //     chapel up to 28, a coping of sandstone (a slab 4 out, 28..34, and a ridge on it up to 40, so rain runs off);
    //   - posts at both ends (only where post0, post1: a corner post is drawn by one side only) and between them evenly,
    //     at most 128 (4 m) apart: a plinth 48 square up to 12, a shaft 44 square up to 64 (2 m), a cap 50 square, a
    //     pyramid on it up to 86. The faces of a post never lie in the planes of the wall (44 against 40 across);
    //   - a chain between every two posts: from the face of one to the face of the next (end0, end1: half the length of
    //     what it hangs from at the ends, 22 for a post, 8 for an iron post of the gate), hanging from 58 above the
    //     ground and sagging 12 in the middle, along the parabola z = top - sag * 4t(1 - t) (t from 0 to 1 along it,
    //     lowest at t = 0.5), so it stays clear of the coping. It is made of links about 8 long, beams along the
    //     parabola, every second one upright (3.5 high, 1.2 thick) and the others flat (1.2 high, 3.5 wide), as the
    //     links of a chain turn; each reaches 0.8 into its neighbours, so the chain has no gaps.
    static void AddParapet(List<LevelBuilder.Brush> brushes, bool alongX, double middle, double a0, double a1, double half,
                           double bottom, bool post0, bool post1, double end0, double end1)
    {
        LevelBuilder.TextureChooser plinth = LevelBuilder.All(DarkPlinth), weathered = LevelBuilder.All(Weathered);
        LevelBuilder.TextureChooser sandstone = LevelBuilder.All(Sandstone), iron = LevelBuilder.All(RustyIron);
        Action<double, double, double, double, double, double, LevelBuilder.TextureChooser> piece =
            (p0, p1, c0, c1, z0, z1, texture) => brushes.Add(alongX ? LevelBuilder.Box(p0, c0, z0, p1, c1, z1, texture)
                                                                   : LevelBuilder.Box(c0, p0, z0, c1, p1, z1, texture));

        double outer = half + 4;
        piece(a0, a1, middle - outer, middle + outer, bottom, Ground + 8, plinth);
        piece(a0, a1, middle - half, middle + half, Ground + 8, Ground + 28, weathered);
        piece(a0, a1, middle - outer, middle + outer, Ground + 28, Ground + 34, sandstone);
        brushes.Add(LevelBuilder.Prism(alongX ? 'x' : 'y', new double[] {
            middle - outer, Ground + 34, middle + outer, Ground + 34, middle, Ground + 40 }, a0, a1, sandstone));

        int gaps = (int)Math.Ceiling((a1 - a0) / 128 - 1e-9);
        double spacing = (a1 - a0) / gaps;
        for (int k = 0; k <= gaps; k++)
        {
            double p = a0 + k * spacing;
            if ((k > 0 || post0) && (k < gaps || post1))
            {
                piece(p - 24, p + 24, middle - 24, middle + 24, bottom, Ground + 12, plinth);
                piece(p - 22, p + 22, middle - 22, middle + 22, Ground + 12, Ground + 64, weathered);
                piece(p - 25, p + 25, middle - 25, middle + 25, Ground + 64, Ground + 70, sandstone);
                brushes.Add(alongX ? LevelBuilder.Pyramid(p - 22, middle - 22, p + 22, middle + 22, Ground + 70, Ground + 86,
                                                          sandstone)
                                   : LevelBuilder.Pyramid(middle - 22, p - 22, middle + 22, p + 22, Ground + 70, Ground + 86,
                                                          sandstone));
            }
            if (k == gaps) break;

            // The chain to the next post.
            double s0 = p + (k == 0 ? end0 : 22), s1 = p + spacing - (k + 1 == gaps ? end1 : 22);
            double top = Ground + 58, sag = 12;
            int links = Math.Max(3, (int)Math.Round((s1 - s0) / 8));
            Func<double, double> height = u => top - sag * 4 * u * (1 - u);
            for (int link = 0; link < links; link++)
            {
                double u0 = (double)link / links, u1 = (double)(link + 1) / links;
                double pa = s0 + (s1 - s0) * u0, za = height(u0), pb = s0 + (s1 - s0) * u1, zb = height(u1);
                double length = Math.Sqrt((pb - pa) * (pb - pa) + (zb - za) * (zb - za));
                double da = (pb - pa) / length * 0.8, dz = (zb - za) / length * 0.8;
                bool upright = link % 2 == 0;
                double thickness = upright ? 3.5 : 1.2, across = upright ? 0.6 : 1.75;
                brushes.Add(LevelBuilder.Beam(alongX ? 'y' : 'x', pa - da, za - dz, pb + da, zb + dz, thickness,
                                              middle - across, middle + across, iron));
            }
        }
    }

    // A house of the village, its middle at (x, y), width wide along its front, its walls height above the water. It is
    // built facing east in its own frame (its front at x 96, 192 deep; y along the front, -width / 2..width / 2), then
    // turned by quarter turns (facing: 0 east, 1 north, 2 west, 3 south; see LevelBuilder.Turned) and moved there.
    //   - the walls: one block of planks from below the water up to the roof (the house is not entered);
    //   - a footing of dark stone 4 out up to 24 above the water, posts of dark beams 12 square at the corners above it,
    //     a band of them 3 out between the storeys (144..152 above the water);
    //   - windows 32 wide and 40 high: a dark opening 1 out of the wall, shutters of planks 14 wide on both sides, 2 out,
    //     a sill of beams 3 out under it. The front has two in the lower storey (48 in from the corners, the door between
    //     them) and three in the upper one; each side one in each storey, in its middle;
    //   - a door of planks in the middle of the front, 40 wide and 80 high on the footing, with a lintel of beams;
    //   - a roof of shingles (planks under it) with its ridge along the front, rising 0.9 per unit, overhanging 16.
    static void AddHouse(List<LevelBuilder.Brush> brushes, double x, double y, double width, double height, int facing)
    {
        LevelBuilder.TextureChooser planks = LevelBuilder.All(Planks), beams = LevelBuilder.All(DarkBeams);
        LevelBuilder.TextureChooser dark = LevelBuilder.All(Charred), shutter = LevelBuilder.All(DoorPlanks);
        double hx = 96, hy = width / 2, bottom = Water - 32, footing = Water + 24, band = Water + 144, top = Water + height;
        List<LevelBuilder.Brush> house = new List<LevelBuilder.Brush>();

        house.Add(LevelBuilder.Box(-hx, -hy, bottom, hx, hy, top, planks));
        house.Add(LevelBuilder.Box(-hx - 4, -hy - 4, bottom, hx + 4, hy + 4, footing, LevelBuilder.All(DarkPlinth)));
        house.Add(LevelBuilder.Box(-hx - 3, -hy - 3, band, hx + 3, hy + 3, band + 8, beams));
        foreach (double sx in new double[] { -hx, hx })
            foreach (double sy in new double[] { -hy, hy })
                house.Add(LevelBuilder.Box(sx - 6, sy - 6, footing, sx + 6, sy + 6, top, beams));
        house.Add(LevelBuilder.Prism('y', new double[] { -hx - 16, top, hx + 16, top, 0, top + (hx + 16) * 0.9 },
                                     -hy - 16, hy + 16, n => n.Z > 0.3 ? Shingles : Planks));

        // A part standing out of a face of the house, from out0 to out1 out of it, from a0 to a1 along it: face 0 is
        // the front (x hx), 1 the north side (y hy), -1 the south side (y -hy).
        Action<int, double, double, double, double, double, double, LevelBuilder.TextureChooser> part =
            (face, out0, out1, a0, a1, z0, z1, texture) => house.Add(
                face == 0 ? LevelBuilder.Box(hx + out0, a0, z0, hx + out1, a1, z1, texture)
                : face > 0 ? LevelBuilder.Box(a0, hy + out0, z0, a1, hy + out1, z1, texture)
                : LevelBuilder.Box(a0, -hy - out1, z0, a1, -hy - out0, z1, texture));
        Action<int, double, double> window = (face, a, z0) =>
        {
            part(face, 0, 1, a - 16, a + 16, z0, z0 + 40, dark);
            part(face, 0, 2, a - 30, a - 16, z0, z0 + 40, shutter);
            part(face, 0, 2, a + 16, a + 30, z0, z0 + 40, shutter);
            part(face, 0, 3, a - 20, a + 20, z0 - 4, z0, beams);
        };
        double side = hy - 48, lower = Water + 56, upper = Water + 176;
        window(0, -side, lower);
        window(0, side, lower);
        foreach (double a in new double[] { -side, 0, side }) window(0, a, upper);
        foreach (int face in new int[] { -1, 1 })
        {
            window(face, 0, lower);
            window(face, 0, upper);
        }
        part(0, 0, 2, -20, 20, footing, footing + 80, shutter);
        part(0, 0, 4, -24, 24, footing + 80, footing + 86, beams);

        foreach (LevelBuilder.Brush brush in house) brushes.Add(LevelBuilder.Turned(brush, facing, x, y));
    }

    // The entities of the courtyard: the start of the player on the dock, facing the bridge, and the light sources
    // that lead the player in (see the boxes of their models in Abomination.fgd: an origin is the middle of the model):
    //   - two torches on the iron posts of the gate (4 m, their south faces at IslandSouth - 8), 3 m above the ground,
    //     facing the bridge: the first light the player sees;
    //   - two torches on the jambs of the portal round the main door (x 304..320 and 448..464, their fronts at
    //     y -44, from the plinth at z 32 to 112; see ChapelShell.AddFront), 2.5 m up, facing the courtyard;
    //   - two torches beside the side door into the graveyard, on the east wall (its outside at x 800) south and north
    //     of the door (y 880..976; the buttress at y 1024 is clear of the north one), facing east.
    public static List<Dictionary<string, string>> Entities()
    {
        return new List<Dictionary<string, string>> {
            LevelBuilder.Entity("info_player_start", 384, DockSouth + 64, Ground + 24, "angle", "90"),
            LevelBuilder.Entity("torch", PathLeft, IslandSouth - 8 - 4.8, Ground + 96, "angle", "270"),
            LevelBuilder.Entity("torch", PathRight, IslandSouth - 8 - 4.8, Ground + 96, "angle", "270"),
            LevelBuilder.Entity("torch", 312, -44 - 4.8, 80, "angle", "270"),
            LevelBuilder.Entity("torch", 456, -44 - 4.8, 80, "angle", "270"),
            LevelBuilder.Entity("torch", 800 + 4.8, 848, 80, "angle", "0"),
            LevelBuilder.Entity("torch", 800 + 4.8, 1008, 80, "angle", "0"),
        };
    }

    public static void Run(string mapPath)
    {
        List<LevelBuilder.Brush> brushes = Build();
        // The player starts in the courtyard now: the start drawn by hand inside the chapel goes.
        int removed = LevelBuilder.WriteLayer(mapPath, "Courtyard", brushes, null, Entities(), c => c == "info_player_start");
        Console.WriteLine("Courtyard: " + brushes.Count + " brushes and " + Entities().Count + " entities written, " + removed +
                          " entities replaced");
    }
}
