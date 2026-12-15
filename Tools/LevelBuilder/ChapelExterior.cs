using System;
using System.Collections.Generic;

// The outside of the chapel that is more than its walls (see ChapelShell.cs for the measures):
//   - the front (the south wall): a deep portal round the main door, three arches one inside the other stepping back
//     into the wall, under a steep gable of its own (a wimperg) between two pinnacles; a rose window in the gable of
//     the nave; a string course under the gable, a moulding along its slopes, a pinnacle on its free corner (the tower
//     stands at the other) and a cross on the end of the ridge;
//   - the apse (the north end): half an octagon instead of a box, a tall narrow window in each of its three faces, a
//     roof of five slopes meeting in one point, and flying buttresses at its four corners: a pier standing out from the
//     corner, a pinnacle on it, and an arch from it to the top of the wall.
//
//   the apse from above                       a flying buttress, from the side
//
//          N  ______                                    pinnacle
//        NW /      \ NE    the octagon: its middle         /\
//          |        |      (384, 1344), 192 from it        ||   flyer: its top straight,
//        W |   *    | E    to every face inside;      wall ||\  its underside a quarter
//          |        |      the straight parts W and E ||   ||  \ of an ellipse
//   ------- nave ------    run from the nave to the   ||___||___\ pier
//                          diagonals                  ||  base   |
public static partial class ChapelShell
{
    // The octagon of the apse: its middle, how far its faces are inside (192) and outside (224) from it, and half the
    // length of a face inside (192 * tan 22.5 degrees = 79.5) and outside.
    const double ApseMiddleX = 384, ApseMiddleY = Length + 64, ApseInner = 192, ApseOuter = ApseInner + Wall;
    static readonly double Tan22 = Math.Tan(Math.PI / 8);

    // The three faces of the octagon round the north (NW, N, NE): the angle (degrees) their outward normal is turned from
    // +y, and that normal.
    static readonly double[] ApseFaceAngles = { 45, 0, -45 };

    // ---------- the front ----------

    // The portal: x PortalLeft..PortalRight, standing out of the wall to y PortalFront, its top PortalTop, the wimperg
    // over it up to WimpergTop (under the rose). Its three arches: pointed, six steps of 12 each closing a seventh of the
    // half width; each arch 32 narrower than the one in front and 8 lower, the last one in front of the door of the wall
    // (128 wide, its top at 112): between the top of the door and the arches the wall shows (a tympanum). The portal is
    // of the weathered stone all over, darker than the sandstone of the wall round it.
    const double PortalLeft = 256, PortalRight = 512, PortalFront = -Wall - 36, PortalTop = 216, WimpergTop = 336;

    // The rose window in the gable: its middle and the radius of its corners (a polygon of 16).
    const double RoseZ = 440, RoseRadius = 88;

    static void AddPortal(List<LevelBuilder.Brush> brushes)
    {
        Func<double, string> stone = z => Weathered;
        for (int k = 0; k < 3; k++)
        {
            double width = 224 - 32 * k, front = PortalFront + 12 * k;
            List<LevelBuilder.Brush> layer = new List<LevelBuilder.Brush>();
            AddWall(layer, true, front, front + 12, PortalLeft, PortalRight, Ground, PortalTop, +1, new List<Opening> {
                new Opening { Along0 = 384 - width / 2, Along1 = 384 + width / 2, Bottom = 0, Springing = 104 - 8 * k,
                              Steps = 6, StepHeight = 12, HasGrate = false } }, stone);
            // All of it the weathered stone (AddWall gives the outside sandstone above OutsideWeatheredTop); the tops of the
            // stones under the arches (z 0), the floor of the portal, the wet flagstones of the landing before it (see
            // Courtyard.cs), which ends at the front of the portal: laid over these tops, at the same height, the two
            // floors flickered through each other.
            foreach (LevelBuilder.Brush brush in layer)
                foreach (LevelBuilder.Face face in brush.Faces)
                {
                    if (face.Texture == Sandstone) face.Texture = Weathered;
                    if (face.Normal.Z > 0.5 && Math.Abs(face.Point.Z) < 0.01) face.Texture = "Episode1/Floor_WetFlagstone";
                }
            brushes.AddRange(layer);
        }
        // The wimperg, and the pinnacles on both sides of the portal, standing out of it.
        brushes.Add(LevelBuilder.Prism('y', new double[] { PortalLeft, PortalTop, PortalRight, PortalTop, 384, WimpergTop },
                                       PortalFront, -Wall, LevelBuilder.All(Weathered)));
        // A moulding along both slopes of the wimperg, standing out of it.
        foreach (double x in new double[] { PortalLeft, PortalRight })
            brushes.Add(LevelBuilder.Beam('y', x, PortalTop + 4, 384, WimpergTop + 4, 8, PortalFront - 6, PortalFront,
                                          LevelBuilder.All(Sandstone)));
        foreach (double x in new double[] { PortalLeft - 8, PortalRight - 16 })
        {
            brushes.Add(LevelBuilder.Box(x, PortalFront - 16, Ground, x + 24, PortalFront, 248, LevelBuilder.All(Weathered)));
            brushes.Add(LevelBuilder.Pyramid(x, PortalFront - 16, x + 24, PortalFront, 248, 312, LevelBuilder.All(Sandstone)));
        }
    }

    // The gable of the south wall with the rose window: the triangle (x -Wall..Width + Wall at eaveZ, up to the ridge)
    // cut into layers at the height of every corner of the hole (a polygon of 16), so every piece is a convex trapezoid:
    // under the hole one piece, beside it a piece on each side in every layer, over it the rest of the triangle.
    static void AddSouthGable(List<LevelBuilder.Brush> brushes, double eaveZ, LevelBuilder.TextureChooser texture)
    {
        // The corners of the hole, from the top round the west side to the bottom (the east side mirrors it).
        int sides = 16;
        double[] hx = new double[sides / 2 + 1], hz = new double[sides / 2 + 1];
        for (int i = 0; i <= sides / 2; i++)
        {
            double angle = Math.PI * 2 * i / sides;
            hx[i] = RoseRadius * Math.Sin(angle);
            hz[i] = RoseZ + RoseRadius * Math.Cos(angle);
        }
        // Half the width of the gable at height z.
        Func<double, double> half = z => (Ridge - z) / Pitch;
        Action<double, double, double, double, double, double> piece = (left0, right0, z0, left1, right1, z1) =>
            brushes.Add(LevelBuilder.Prism('y', new double[] { left0, z0, right0, z0, right1, z1, left1, z1 }, -Wall, 0,
                                           texture));
        double bottom = hz[sides / 2], top = hz[0];
        piece(384 - half(eaveZ), 384 + half(eaveZ), eaveZ, 384 - half(bottom), 384 + half(bottom), bottom);
        for (int i = sides / 2; i > 0; i--)
        {
            double z0 = hz[i], z1 = hz[i - 1];
            // West of the hole and east of it: from the edge of the gable to the edge of the hole (|hx| is its half width).
            piece(384 - half(z0), 384 - Math.Abs(hx[i]), z0, 384 - half(z1), 384 - Math.Abs(hx[i - 1]), z1);
            piece(384 + Math.Abs(hx[i]), 384 + half(z0), z0, 384 + Math.Abs(hx[i - 1]), 384 + half(z1), z1);
        }
        brushes.Add(LevelBuilder.Prism('y', new double[] { 384 - half(top), top, 384 + half(top), top, 384, Ridge }, -Wall,
                                       0, texture));
    }

    // The rose window in the hole of the gable: a pane of stained glass in the middle of the wall, letting the light into
    // the nave (the diamonds of the middle of Window_RoseGlass, 48 x 48 pixels of it over the whole rose), its tracery of stone (a hub, a ring halfway out,
    // eight spokes) and a moulded ring round it on the face of the gable.
    static void AddRose(List<LevelBuilder.Brush> brushes)
    {
        int sides = 16;
        double[] outline = new double[sides * 2];
        for (int i = 0; i < sides; i++)
        {
            double angle = Math.PI * 2 * i / sides;
            outline[i * 2] = 384 + RoseRadius * Math.Sin(angle);
            outline[i * 2 + 1] = RoseZ + RoseRadius * Math.Cos(angle);
        }
        LevelBuilder.Brush pane = LevelBuilder.Prism('y', outline, -18, -14, LevelBuilder.All(RoseGlass));
        double scale = RoseRadius * 2 / 48;
        foreach (LevelBuilder.Face face in pane.Faces)
        {
            face.ScaleU = face.ScaleV = scale;
            // Pixel 8 of the texture at the west edge of the rose, pixel 56 at its top.
            face.OffsetU = 8 - (384 - RoseRadius) / scale;
            face.OffsetV = 56 + (RoseZ + RoseRadius) / scale;
        }
        brushes.Add(pane);

        LevelBuilder.TextureChooser sandstone = LevelBuilder.All(Sandstone);
        brushes.Add(LevelBuilder.Prism('y', Polygon(384, RoseZ, 14, 8, 0), -24, -8, sandstone));
        for (int i = 0; i < 8; i++)
        {
            double a = Math.PI * 2 * i / 8, b = Math.PI * 2 * (i + 1) / 8;
            brushes.Add(LevelBuilder.Beam('y', 384 + 12 * Math.Sin(a), RoseZ + 12 * Math.Cos(a), 384 + RoseRadius *
                                          Math.Sin(a), RoseZ + RoseRadius * Math.Cos(a), 6, -22, -10, sandstone));
            brushes.Add(LevelBuilder.Beam('y', 384 + 48 * Math.Sin(a), RoseZ + 48 * Math.Cos(a), 384 + 48 * Math.Sin(b),
                                          RoseZ + 48 * Math.Cos(b), 6, -22, -10, sandstone));
        }
        for (int i = 0; i < sides; i++)
        {
            double a = Math.PI * 2 * i / sides, b = Math.PI * 2 * (i + 1) / sides, r = RoseRadius + 6;
            brushes.Add(LevelBuilder.Beam('y', 384 + r * Math.Sin(a), RoseZ + r * Math.Cos(a), 384 + r * Math.Sin(b),
                                          RoseZ + r * Math.Cos(b), 12, -Wall - 8, -Wall, sandstone));
        }
    }

    // The rest of the front: a string course under the gable (over the windows), a moulding along both slopes of the
    // gable just under the roof, a pinnacle on the east corner, a cross on the end of the ridge.
    static void AddFrontTrim(List<LevelBuilder.Brush> brushes)
    {
        LevelBuilder.TextureChooser sandstone = LevelBuilder.All(Sandstone);
        brushes.Add(LevelBuilder.Box(96, -Wall - 8, 304, Width + Wall, -Wall, 316, sandstone));
        double eaveZ = Height - Pitch * Wall;
        foreach (double sign in new double[] { -1, 1 })
        {
            double corner = 384 + sign * (384 + Wall);
            brushes.Add(LevelBuilder.Beam('y', corner, eaveZ - 10, 384, Ridge - 10, 12, -Wall - 8, -Wall, sandstone));
        }
        // The pinnacle stands through the overhang of the roof; its faces are kept off the plane of the end of the roof
        // (y -Wall - Overhang), where the two would flicker.
        double x0 = Width + Wall - 16, y0 = -Wall - 56;
        AddStoneBox(brushes, x0, y0, Ground, x0 + 48, y0 + 48, 400);
        brushes.Add(LevelBuilder.Pyramid(x0, y0, x0 + 48, y0 + 48, 400, 496, sandstone));
        // The cross on the roof over the gable: a post and an arm, on the ridge above its end.
        double roofTop = Ridge + RoofThickness, y = -Wall - 24;
        brushes.Add(LevelBuilder.Box(376, y - 8, roofTop - 8, 392, y + 8, roofTop + 112, sandstone));
        brushes.Add(LevelBuilder.Box(352, y - 8, roofTop + 64, 416, y + 8, roofTop + 80, sandstone));
    }

    // ---------- the apse ----------

    // The walls of the apse: the straight parts west and east (from the nave to the diagonals), then the three faces of
    // the octagon, each built along x round the origin (its inside at y 0, outside at y Wall) and turned into place, with
    // a tall narrow window; the corners between the faces (a wedge the straight pieces leave outside) are filled.
    static void AddApseWalls(List<LevelBuilder.Brush> brushes)
    {
        double innerHalf = ApseInner * Tan22, cornerY = ApseMiddleY + innerHalf;
        AddWall(brushes, false, ApseLeft - Wall, ApseLeft, Length + Wall, cornerY, 0, Height, +1, new List<Opening>());
        AddWall(brushes, false, ApseRight, ApseRight + Wall, Length + Wall, cornerY, 0, Height, -1, new List<Opening>());
        foreach (double angle in ApseFaceAngles)
        {
            List<LevelBuilder.Brush> face = new List<LevelBuilder.Brush>();
            AddWall(face, true, 0, Wall, -innerHalf, innerHalf, 0, Height, -1, new List<Opening> {
                new Opening { Along0 = -28, Along1 = 28, Bottom = 112, Springing = 240 } });
            double[] middle = ApsePoint(angle, ApseInner, 0);
            foreach (LevelBuilder.Brush brush in face) brushes.Add(LevelBuilder.Rotated(brush, angle, middle[0], middle[1], 0));
        }
        // The wedges at the four corners: between the inner corner and the outer ends of the two faces meeting there.
        double[] faceAngles = { 90, 45, 0, -45, -90 };
        for (int i = 0; i + 1 < faceAngles.Length; i++)
        {
            double cornerAngle = (faceAngles[i] + faceAngles[i + 1]) / 2;
            double[] inner = ApsePoint(cornerAngle, ApseInner / Math.Cos(Math.PI / 8), 0);
            double[] a = Offset(inner, faceAngles[i], Wall), b = Offset(inner, faceAngles[i + 1], Wall);
            double[] wedge = { inner[0], inner[1], a[0], a[1], b[0], b[1] };
            brushes.Add(LevelBuilder.Prism('z', wedge, 0, OutsideWeatheredTop, LevelBuilder.All(Weathered)));
            brushes.Add(LevelBuilder.Prism('z', wedge, OutsideWeatheredTop, Height, LevelBuilder.All(Sandstone)));
        }
    }

    // The foundation (the outline of the outside of the apse, from the ground to the floor) and the plinth round it.
    static void AddApseBase(List<LevelBuilder.Brush> brushes, LevelBuilder.TextureChooser floor,
                            LevelBuilder.TextureChooser plinth)
    {
        brushes.Add(LevelBuilder.Frustum(ApseOutline(ApseOuter), Ground, 0, 1, 0, 0, floor));
        double outerHalf = ApseOuter * Tan22, cornerY = ApseMiddleY + outerHalf;
        brushes.Add(LevelBuilder.Box(ApseLeft - 48, Length + 48, Ground, ApseLeft - Wall, cornerY, 32, plinth));
        brushes.Add(LevelBuilder.Box(ApseRight + Wall, Length + 48, Ground, ApseRight + 48, cornerY, 32, plinth));
        foreach (double angle in ApseFaceAngles)
        {
            double[] middle = ApsePoint(angle, ApseInner, 0);
            brushes.Add(LevelBuilder.Rotated(LevelBuilder.Box(-outerHalf, Wall, Ground, outerHalf, Wall + 16, 32, plinth),
                                             angle, middle[0], middle[1], 0));
        }
    }

    // The roof of the apse: five slopes of the pitch of the nave, each over a side of the outline of its eaves (the
    // octagon 48 out of the walls), rising to the point over the middle (as high as the ridge of a gabled roof as wide);
    // the slopes W and E reach back to the nave and meet over the middle line. Inside one truss: a tie beam across the
    // straight part and a king post under the point, and the ridge beam back to the nave.
    static void AddApseRoof(List<LevelBuilder.Brush> brushes, LevelBuilder.TextureChooser roof,
                            LevelBuilder.TextureChooser planks)
    {
        double reach = ApseOuter + Overhang, eaveHalf = reach * Tan22, eaveUnder = Height - Pitch * (reach - ApseInner);
        double mx = ApseMiddleX, my = ApseMiddleY, south = Length + Wall;
        double[] w = { mx - reach, my + eaveHalf }, nw = { mx - eaveHalf, my + reach };
        double[] ne = { mx + eaveHalf, my + reach }, e = { mx + reach, my + eaveHalf };
        double s = Math.Sqrt(0.5), thickness = 24;
        brushes.Add(SlopedSlab(new double[] { mx - reach, south, mx, south, mx, my, w[0], w[1] },
                               mx - reach, south, 1, 0, eaveUnder, thickness, roof));
        brushes.Add(SlopedSlab(new double[] { w[0], w[1], mx, my, nw[0], nw[1] }, w[0], w[1], s, -s, eaveUnder, thickness,
                               roof));
        brushes.Add(SlopedSlab(new double[] { nw[0], nw[1], mx, my, ne[0], ne[1] }, nw[0], nw[1], 0, -1, eaveUnder,
                               thickness, roof));
        brushes.Add(SlopedSlab(new double[] { ne[0], ne[1], mx, my, e[0], e[1] }, e[0], e[1], -s, -s, eaveUnder, thickness,
                               roof));
        brushes.Add(SlopedSlab(new double[] { e[0], e[1], mx, my, mx, south, mx + reach, south },
                               mx + reach, south, -1, 0, eaveUnder, thickness, roof));

        double point = Height + Pitch * ApseInner;
        brushes.Add(LevelBuilder.Box(ApseLeft - 16, my - 12, Height, ApseRight + 16, my + 12, Height + 24, planks));
        brushes.Add(LevelBuilder.Box(mx - 12, my - 12, Height + 24, mx + 12, my + 12, point, planks));
        brushes.Add(LevelBuilder.Box(mx - 12, south, point - 24, mx + 12, my - 12, point, planks));
    }

    // The flying buttresses at the four corners of the octagon, each built along x out from the outer corner (the
    // bisector of the corner) and turned into place:
    //   - the base, from the ground to 128, from inside the corner out to the pier;
    //   - the pier at the far end, a pinnacle on it;
    //   - the flyer from the pier to the corner: its top straight from 260 at the wall down to the pier, its underside a
    //     quarter of an ellipse from 236 at the wall down to the pier, in 6 slices; under the eaves of the roof all the
    //     way (they are 296 high at the wall and fall 0.69 for every unit out along the corner).
    // The corners at the diagonals reach 112 out, well past the eaves of the roof: their piers rise to 384, the
    // pinnacles to 464. Those at the north reach 56 (the gravel path behind the apse is close), under the eaves: their
    // piers stop at 240, the pinnacles at 256, under the roof.
    static void AddFlyingButtresses(List<LevelBuilder.Brush> brushes)
    {
        double[] cornerAngles = { 67.5, 22.5, -22.5, -67.5 }, reaches = { 112, 56, 56, 112 }, piers = { 32, 24, 24, 32 };
        double[] pierTops = { 384, 240, 240, 384 }, pinnacleTops = { 464, 256, 256, 464 };
        double[] flyerTops = { 244, 224, 224, 244 }, flyerUnders = { 168, 200, 200, 168 };
        LevelBuilder.TextureChooser sandstone = LevelBuilder.All(Sandstone);
        for (int c = 0; c < 4; c++)
        {
            List<LevelBuilder.Brush> parts = new List<LevelBuilder.Brush>();
            double reach = reaches[c], pier = piers[c], gap = reach - pier;
            AddStoneBox(parts, -24, -16, Ground, reach, 16, 128);
            parts.Add(LevelBuilder.Prism('y', new double[] { gap, 128, reach, 128, reach, 144 }, -16, 16, sandstone));
            AddStoneBox(parts, gap, -16, 128, reach, 16, pierTops[c]);
            parts.Add(LevelBuilder.Pyramid(gap, -16, reach, 16, pierTops[c], pinnacleTops[c], sandstone));
            int slices = 6;
            for (int i = 0; i < slices; i++)
            {
                double x0 = gap * i / slices, x1 = gap * (i + 1) / slices;
                double flyerTop = flyerTops[c], flyerUnder = flyerUnders[c];
                Func<double, double> top = x => 260 - (260 - flyerTop) * x / gap;
                Func<double, double> under = x =>
                    flyerUnder + (236 - flyerUnder) * Math.Sqrt(Math.Max(0, 1 - (x / gap) * (x / gap)));
                parts.Add(LevelBuilder.Prism('y', new double[] { x0, under(x0), x1, under(x1), x1, top(x1), x0, top(x0) },
                                             -12, 12, sandstone));
            }
            // Out along the bisector: x turned from +x to the direction of the corner (its angle from +y, plus 90).
            double[] corner = ApsePoint(cornerAngles[c], ApseOuter / Math.Cos(Math.PI / 8), 0);
            foreach (LevelBuilder.Brush brush in parts)
                brushes.Add(LevelBuilder.Rotated(brush, cornerAngles[c] + 90, corner[0], corner[1], 0));
        }
    }

    // The preview of the chapel (see Preview.ps1 -Set chapel): a map of its own with the shell, the interior and the bell
    // tower on a floor of mud at the height of the ground. Returns the labels for the page.
    public static string RunPreview(string mapPath)
    {
        System.IO.Directory.CreateDirectory(System.IO.Path.GetDirectoryName(mapPath));
        System.IO.File.WriteAllText(mapPath, "// Game: Abomination\r\n// Format: Valve\r\n// entity 0\r\n{\r\n" +
                                             "\"mapversion\" \"220\"\r\n\"classname\" \"worldspawn\"\r\n}\r\n");
        List<LevelBuilder.Brush> brushes = new List<LevelBuilder.Brush>();
        brushes.Add(LevelBuilder.Box(-512, -640, Ground - 32, 1280, 2048, Ground, LevelBuilder.All("Episode1/Floor_Mud")));
        brushes.AddRange(Build());
        brushes.AddRange(ChapelInterior.Build());
        brushes.AddRange(BellTower.Build());
        LevelBuilder.WriteLayer(mapPath, "Chapel", brushes, null, null, null);
        Console.WriteLine("Chapel: " + brushes.Count + " brushes in the preview");
        return "[['Front', 384, -300, 700], ['Apse', 384, 1800, 600]]";
    }

    // ---------- helpers ----------

    // The point at distance from the middle of the octagon, in the direction turned angle degrees from +y (towards -x
    // for a positive angle, as LevelBuilder.Rotated turns), moved along by along.
    static double[] ApsePoint(double angle, double distance, double along)
    {
        double r = angle * Math.PI / 180;
        return new double[] { ApseMiddleX - distance * Math.Sin(r) + along * Math.Cos(r),
                              ApseMiddleY + distance * Math.Cos(r) + along * Math.Sin(r) };
    }

    static double[] Offset(double[] p, double angle, double distance)
    {
        double r = angle * Math.PI / 180;
        return new double[] { p[0] - distance * Math.Sin(r), p[1] + distance * Math.Cos(r) };
    }

    // The outline of the apse at distance from the middle of the octagon: from the nave round the north and back.
    static double[] ApseOutline(double distance)
    {
        double half = distance * Tan22, mx = ApseMiddleX, my = ApseMiddleY, south = Length + Wall;
        return new double[] { mx - distance, south, mx + distance, south, mx + distance, my + half, mx + half,
                              my + distance, mx - half, my + distance, mx - distance, my + half };
    }

    // A regular polygon round (x, z) in the plane of x and z: sides corners at radius, the first turned by start.
    static double[] Polygon(double x, double z, double radius, int sides, double start)
    {
        double[] points = new double[sides * 2];
        for (int i = 0; i < sides; i++)
        {
            double a = start + Math.PI * 2 * i / sides;
            points[i * 2] = x + radius * Math.Sin(a);
            points[i * 2 + 1] = z + radius * Math.Cos(a);
        }
        return points;
    }

    // A box of the stone of the outside: weathered below OutsideWeatheredTop, sandstone above (two boxes if it crosses).
    static void AddStoneBox(List<LevelBuilder.Brush> brushes, double x0, double y0, double z0, double x1, double y1,
                            double z1)
    {
        if (z0 < OutsideWeatheredTop)
            brushes.Add(LevelBuilder.Box(x0, y0, z0, x1, y1, Math.Min(z1, OutsideWeatheredTop), LevelBuilder.All(Weathered)));
        if (z1 > OutsideWeatheredTop)
            brushes.Add(LevelBuilder.Box(x0, y0, Math.Max(z0, OutsideWeatheredTop), x1, y1, z1, LevelBuilder.All(Sandstone)));
    }

    // A slope of a roof: a slab over a convex outline in plan (x, y pairs), its underside rising with Pitch from the edge
    // of its eaves (through (ex, ey), level, across the inward direction (ix, iy)) at height eaveUnder; thickness thick
    // measured upwards. Its sides are upright over the outline. The underside is z = eaveUnder + Pitch * d, d how far a
    // point is in from the eaves: (p - e) . i; the inside of the slab is above it, so its outward normal points down and
    // out: (Pitch * i, -1), and the top's (-Pitch * i, 1).
    static LevelBuilder.Brush SlopedSlab(double[] outline, double ex, double ey, double ix, double iy, double eaveUnder,
                                         double thickness, LevelBuilder.TextureChooser texture)
    {
        LevelBuilder.Brush brush = LevelBuilder.Prism('z', outline, 0, 1, texture);
        brush.Faces.RemoveRange(brush.Faces.Count - 2, 2);
        LevelBuilder.Vec down = new LevelBuilder.Vec(Pitch * ix, Pitch * iy, -1).Normalized();
        LevelBuilder.Vec up = new LevelBuilder.Vec(-Pitch * ix, -Pitch * iy, 1).Normalized();
        brush.Faces.Add(new LevelBuilder.Face { Point = new LevelBuilder.Vec(ex, ey, eaveUnder), Normal = down,
                                                Texture = texture(down) });
        brush.Faces.Add(new LevelBuilder.Face { Point = new LevelBuilder.Vec(ex, ey, eaveUnder + thickness), Normal = up,
                                                Texture = texture(up) });
        return brush;
    }
}
