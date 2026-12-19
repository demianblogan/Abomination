using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Threading.Tasks;

// What of the level the camera of the menu really sees, found by rays (see MenuScene.cs). The view cut by the edges of the
// screen still holds everything behind the walls: the inside of the chapel, the town behind it. So rays go out of the eyes
// through the screen, as many as the pixels of a small window, and a brush stays only if
//   - a ray from the eyes meets it first (it is seen),
//   - or a ray from a seen point towards the sun meets it first (it throws its shadow on what is seen),
//   - or a ray from a seen point to the sky around it meets it first (it hides some sky from that point, so the baked light
//     of the sky and its bounces stay as in the level),
//   - or a seen point lies on it or next to it (a small piece between two rays: a trim, a bar of a grate).
// A ray goes on through a face that does not stop the eye: a cut-out picture (bare branches of a flat tree, a grate), water,
// a face that is not drawn (Common/NoDraw, Common/Clip). A brush seen through its cut-outs stays; a hidden face does not
// make its brush seen. Models are not hit by rays; they stay by the view, as before.
public static partial class MenuScene
{
    // The rays from the eyes: a grid this many rows high, as wide as the widest screen (WidestAspectRatio), over the view
    // with its margins: about one ray for every 2 x 2 pixels of a 1080p screen.
    const int ScreenRayRows = 600;

    // From every this many seen points, SkyRayCount rays to the sky around it (spread like the light of the sky falls, more
    // of them straight up than sideways), each up to SkyRayLength (50 m): what hides the sky further away is too small
    // in the sky of the point to change its light.
    const int SkyRayEvery = 16;
    const int SkyRayCount = 24;
    const double SkyRayLength = 1600;

    // How close to a seen point a brush still counts as seen (map units, half a texture pixel of 1 m textures).
    const double NearSeenPoint = 8;

    // How far a ray starts from the face it leaves, so it does not hit that face again.
    const double RayStartOffset = 0.5;

    // --- Brushes --------------------------------------------------------------------------------------------------------

    // How a face of a brush treats a ray that meets it.
    enum FaceKind
    {
        Solid,       // Stops the ray: the brush is seen.
        SeeThrough,  // The brush is seen, the ray goes on (cut-outs, water).
        Hidden,      // Not drawn: the ray goes on, the brush is not seen through it.
    }

    class Brush
    {
        public List<Plane> Planes;
        public FaceKind[] Faces;
        public Box Box;
        public bool IsKept;

        // Left out of the scene whatever the rays say (see CutAway.cs); rays go through where it was.
        public bool IsLeftOut;
    }

    // The textures that do not stop a ray: Common/* except the sky (not drawn), water and puddles (seen through, they
    // reflect and refract), and every picture with a cut-out texel, an alpha below 128 like the game cuts it out
    // (Renderer::GLTexture::CutOutAlpha).
    static Dictionary<string, FaceKind> s_textureKinds = new Dictionary<string, FaceKind>();

    static FaceKind FindTextureKind(string texture, string texturesFolder)
    {
        FaceKind kind;
        if (s_textureKinds.TryGetValue(texture, out kind))
            return kind;

        if (texture.StartsWith("Common/"))
            kind = texture == "Common/Sky" ? FaceKind.Solid : FaceKind.Hidden;
        else if (texture.EndsWith("/Water") || texture.Contains("/Puddle"))
            kind = FaceKind.SeeThrough;
        else
            kind = HasCutOuts(Path.Combine(texturesFolder, texture + ".png")) ? FaceKind.SeeThrough : FaceKind.Solid;
        s_textureKinds[texture] = kind;
        return kind;
    }

    static bool HasCutOuts(string path)
    {
        if (!File.Exists(path))
            return false;
        using (var bitmap = new Bitmap(path))
        {
            if (!Image.IsAlphaPixelFormat(bitmap.PixelFormat))
                return false;

            // The pixels as 4 bytes each (blue, green, red, alpha), copied out at once: GetPixel is a hundred times slower.
            var rectangle = new Rectangle(0, 0, bitmap.Width, bitmap.Height);
            BitmapData data = bitmap.LockBits(rectangle, ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
            var bytes = new byte[data.Stride * data.Height];
            System.Runtime.InteropServices.Marshal.Copy(data.Scan0, bytes, 0, bytes.Length);
            bitmap.UnlockBits(data);
            for (int y = 0; y < data.Height; ++y)
                for (int x = 0; x < data.Width; ++x)
                    if (bytes[y * data.Stride + x * 4 + 3] < 128)
                        return true;
            return false;
        }
    }

    // The texture of a face line: the word after the third point, "( .. ) ( .. ) ( .. ) Episode1/Wall_MossyBlocks [ ..".
    static string ReadFaceTexture(string faceLine)
    {
        string afterPoints = faceLine.Substring(faceLine.LastIndexOf(')') + 1).Trim();
        return afterPoints.Substring(0, afterPoints.IndexOf(' '));
    }

    // --- A tree of boxes (BVH) ------------------------------------------------------------------------------------------

    // Every node holds the box around its brushes; a leaf a few brushes, any other node two children. A ray skips the
    // whole node when it misses its box, so it meets only some dozens of the tens of thousands of brushes.
    class Node
    {
        public Box Box;
        public Node Left, Right;
        public List<int> Brushes;
    }

    const int LeafSize = 4;

    static Node Build(List<Brush> brushes, List<int> indices)
    {
        var node = new Node { Box = Around(brushes, indices) };
        if (indices.Count <= LeafSize)
        {
            node.Brushes = indices;
            return node;
        }

        // Split at the middle brush along the longest side of the box around the centers.
        Box centers = new Box { Min = new Vec(double.MaxValue, double.MaxValue, double.MaxValue),
                                Max = new Vec(double.MinValue, double.MinValue, double.MinValue) };
        foreach (int i in indices)
            centers = Grow(centers, Center(brushes[i].Box));
        Vec size = centers.Max - centers.Min;
        int axis = size.X >= size.Y && size.X >= size.Z ? 0 : (size.Y >= size.Z ? 1 : 2);
        indices.Sort((a, b) => Axis(Center(brushes[a].Box), axis).CompareTo(Axis(Center(brushes[b].Box), axis)));
        int half = indices.Count / 2;
        node.Left = Build(brushes, indices.GetRange(0, half));
        node.Right = Build(brushes, indices.GetRange(half, indices.Count - half));
        return node;
    }

    static Box Around(List<Brush> brushes, List<int> indices)
    {
        Box box = new Box { Min = new Vec(double.MaxValue, double.MaxValue, double.MaxValue),
                            Max = new Vec(double.MinValue, double.MinValue, double.MinValue) };
        foreach (int i in indices)
        {
            box = Grow(box, brushes[i].Box.Min);
            box = Grow(box, brushes[i].Box.Max);
        }
        return box;
    }

    static Box Grow(Box box, Vec p)
    {
        return new Box { Min = new Vec(Math.Min(box.Min.X, p.X), Math.Min(box.Min.Y, p.Y), Math.Min(box.Min.Z, p.Z)),
                         Max = new Vec(Math.Max(box.Max.X, p.X), Math.Max(box.Max.Y, p.Y), Math.Max(box.Max.Z, p.Z)) };
    }

    static Vec Center(Box box)
    {
        return (box.Min + box.Max) * 0.5;
    }

    static double Axis(Vec v, int axis)
    {
        return axis == 0 ? v.X : (axis == 1 ? v.Y : v.Z);
    }

    // Where a ray o + t d meets a box, by the slab method: for each axis the t where it enters and leaves the two planes
    // of that axis; the ray is inside the box between the latest entry and the earliest exit.
    static bool HitsBox(Box box, Vec o, Vec inverseD, double maxT)
    {
        double t1 = (box.Min.X - o.X) * inverseD.X, t2 = (box.Max.X - o.X) * inverseD.X;
        double near = Math.Min(t1, t2), far = Math.Max(t1, t2);
        t1 = (box.Min.Y - o.Y) * inverseD.Y; t2 = (box.Max.Y - o.Y) * inverseD.Y;
        near = Math.Max(near, Math.Min(t1, t2)); far = Math.Min(far, Math.Max(t1, t2));
        t1 = (box.Min.Z - o.Z) * inverseD.Z; t2 = (box.Max.Z - o.Z) * inverseD.Z;
        near = Math.Max(near, Math.Min(t1, t2)); far = Math.Min(far, Math.Max(t1, t2));
        return near <= far && far >= 0 && near <= maxT;
    }

    // Where a ray enters a brush: the brush is the space behind all its planes; the ray enters it at the last plane it
    // crosses inwards (d . n < 0) and leaves it at the first it crosses outwards. tEnter < 0 means it starts inside: no hit.
    struct Hit
    {
        public int Brush;
        public double T;
        public int Face;
    }

    static bool HitsBrush(Brush brush, Vec o, Vec d, out double tEnter, out int face)
    {
        tEnter = double.MinValue;
        face = -1;
        double tExit = double.MaxValue;
        for (int i = 0; i < brush.Planes.Count; ++i)
        {
            Plane plane = brush.Planes[i];
            double along = plane.Normal.Dot(d);
            double distance = plane.Distance - plane.Normal.Dot(o);
            if (Math.Abs(along) < 1e-12)
            {
                if (distance < 0)
                    return false; // Parallel to the plane and outside it.
                continue;
            }
            double t = distance / along;
            if (along < 0)
            {
                if (t > tEnter)
                {
                    tEnter = t;
                    face = i;
                }
            }
            else if (t < tExit)
                tExit = t;
        }
        return face >= 0 && tEnter >= 0 && tEnter <= tExit;
    }

    // Follows a ray up to maxT: every brush it meets on the way, nearest first, until a solid face stops it. Marks the brushes
    // seen; returns the stop (its brush -1 if the ray went on to maxT).
    static Hit Trace(List<Brush> brushes, Node root, Vec o, Vec d, double maxT)
    {
        var hits = new List<Hit>();
        Vec inverseD = new Vec(1 / d.X, 1 / d.Y, 1 / d.Z);
        var stack = new Stack<Node>();
        stack.Push(root);
        while (stack.Count > 0)
        {
            Node node = stack.Pop();
            if (!HitsBox(node.Box, o, inverseD, maxT))
                continue;
            if (node.Brushes == null)
            {
                stack.Push(node.Left);
                stack.Push(node.Right);
                continue;
            }
            foreach (int i in node.Brushes)
            {
                double t;
                int face;
                if (HitsBrush(brushes[i], o, d, out t, out face) && t <= maxT)
                    hits.Add(new Hit { Brush = i, T = t, Face = face });
            }
        }

        hits.Sort((a, b) => a.T.CompareTo(b.T));
        foreach (Hit hit in hits)
        {
            FaceKind kind = brushes[hit.Brush].Faces[hit.Face];
            if (kind == FaceKind.Hidden)
                continue;
            brushes[hit.Brush].IsKept = true;
            if (kind == FaceKind.Solid)
                return hit;
        }
        return new Hit { Brush = -1 };
    }

    // Marks every brush whose box, grown by NearSeenPoint, holds the point.
    static void KeepAround(List<Brush> brushes, Node root, Vec p)
    {
        var stack = new Stack<Node>();
        stack.Push(root);
        while (stack.Count > 0)
        {
            Node node = stack.Pop();
            if (!IsNear(node.Box, p))
                continue;
            if (node.Brushes == null)
            {
                stack.Push(node.Left);
                stack.Push(node.Right);
                continue;
            }
            foreach (int i in node.Brushes)
                if (IsNear(brushes[i].Box, p))
                    brushes[i].IsKept = true;
        }
    }

    static bool IsNear(Box box, Vec p)
    {
        return p.X >= box.Min.X - NearSeenPoint && p.X <= box.Max.X + NearSeenPoint &&
               p.Y >= box.Min.Y - NearSeenPoint && p.Y <= box.Max.Y + NearSeenPoint &&
               p.Z >= box.Min.Z - NearSeenPoint && p.Z <= box.Max.Z + NearSeenPoint;
    }

    // --- The rays -------------------------------------------------------------------------------------------------------

    // Marks the brushes kept (Brush.IsKept). Rays of different rows run on all cores at once; a brush is only ever marked
    // as kept, never unmarked, so two rows marking the same brush do no harm.
    static void FindSeenBrushes(List<Brush> brushes, Vec eyes, Vec forward, Vec towardsSun)
    {
        var all = new List<int>();
        for (int i = 0; i < brushes.Count; ++i)
            if (!brushes[i].IsLeftOut)
                all.Add(i);
        Node root = Build(brushes, all);

        Vec right = forward.Cross(new Vec(0, 0, 1)).Normalized();
        Vec up = right.Cross(forward);
        double tanHalfVertical = Math.Tan((VerticalFieldOfView / 2 + MarginDegrees) * Math.PI / 180);
        double tanHalfHorizontal = Math.Tan(Math.Atan(Math.Tan(VerticalFieldOfView / 2 * Math.PI / 180) *
                                                      WidestAspectRatio) + MarginDegrees * Math.PI / 180);
        int columns = (int)(ScreenRayRows * tanHalfHorizontal / tanHalfVertical);

        Parallel.For(0, ScreenRayRows, row =>
        {
            var random = new Random(row);
            for (int column = 0; column < columns; ++column)
            {
                // The point of the screen of this ray, -1..1 across and down to up, onto the plane 1 unit before the eyes.
                double x = (2.0 * (column + 0.5) / columns - 1.0) * tanHalfHorizontal;
                double y = (1.0 - 2.0 * (row + 0.5) / ScreenRayRows) * tanHalfVertical;
                Vec d = (forward + right * x + up * y).Normalized();
                Hit hit = Trace(brushes, root, eyes, d, double.MaxValue);
                if (hit.Brush < 0)
                    continue;

                Vec point = eyes + d * hit.T;
                Vec normal = brushes[hit.Brush].Planes[hit.Face].Normal;
                Vec start = point + normal * RayStartOffset;
                KeepAround(brushes, root, point);

                // The sun, if the face looks towards it.
                if (normal.Dot(towardsSun) > 0)
                    Trace(brushes, root, start, towardsSun, double.MaxValue);

                // The sky around, from some of the points: directions around the normal, more of them near it (cosine
                // weighted: r = sqrt(u) on a disc, lifted onto the half sphere above the face).
                if ((row * columns + column) % SkyRayEvery != 0)
                    continue;
                Vec tangent = (Math.Abs(normal.Z) < 0.9 ? new Vec(0, 0, 1) : new Vec(1, 0, 0)).Cross(normal).Normalized();
                Vec bitangent = normal.Cross(tangent);
                for (int i = 0; i < SkyRayCount; ++i)
                {
                    double radius = Math.Sqrt(random.NextDouble()), angle = 2 * Math.PI * random.NextDouble();
                    double a = radius * Math.Cos(angle), b = radius * Math.Sin(angle);
                    Vec direction = tangent * a + bitangent * b + normal * Math.Sqrt(Math.Max(0, 1 - a * a - b * b));
                    Trace(brushes, root, start, direction.Normalized(), SkyRayLength);
                }
            }
        });
    }
}
