# Makes the pictures of the GAMEPAD tab of the options (Assets/UI/Images/Gamepad) from the drawings of the Xbox and the
# PlayStation gamepads of "Xelu's Free Controller Prompts" (CC0, see Documentation/ASSETS.md): white lines on transparency,
# 1452 x 940. The logos are taken off; every button is cut out into a picture of its own, so the menu lights it; the lines
# of the captions, the dashed ring of the dead zone and the waves of the vibration are drawn here. Everything is white:
# the interface colors it (image-color in Options.rcss), two pixels to a dp.
#
# Run from the repository root:
#   Tools/GamepadPictures/Make.ps1 -Source <folder with XboxSeriesX_Diagram.png and PS5_Diagram.png> [-Layout <file>]
# -Layout: also writes the elements of both gamepads with their places, for Assets/UI/Options.rml.
param([Parameter(Mandatory = $true)][string]$Source, [string]$Layout = '')
$ErrorActionPreference = 'Stop'

Add-Type -ReferencedAssemblies System.Drawing @'
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;

public static class GamepadPictures
{
    // A pixel of the drawing in dp of the interface, and where the drawing stands in the block of the picture (dp).
    const double Scale = 400.0 / 1452.0;
    const double Left = 112.0, Top = 30.0, BlockWidth = 624.0;
    // Pixels of the game's pictures to a dp.
    const double Density = 2.0;
    // How far from the inside of a button its outline is taken with it (pixels of the drawing).
    const int OutlineReach = 8;
    // The alpha of the inside of a button cut out: a wash of color, its outline full.
    const byte InsideAlpha = 90;

    static int width, height;
    static byte[] lines;

    static string Number(double value) { return value.ToString("0.0", CultureInfo.InvariantCulture); }

    static Bitmap ToBitmap(byte[] alpha)
    {
        var bitmap = new Bitmap(width, height, PixelFormat.Format32bppArgb);
        var data = bitmap.LockBits(new Rectangle(0, 0, width, height), ImageLockMode.WriteOnly, bitmap.PixelFormat);
        var pixels = new byte[width * height * 4];
        for (int i = 0; i < alpha.Length; i++)
        {
            pixels[4 * i] = pixels[4 * i + 1] = pixels[4 * i + 2] = 255;
            pixels[4 * i + 3] = alpha[i];
        }
        Marshal.Copy(pixels, 0, data.Scan0, pixels.Length);
        bitmap.UnlockBits(data);
        return bitmap;
    }

    // The part of the drawing in box, at the density of the game; darker: how much stronger its lines become (thin lines
    // made smaller turn pale).
    static void Save(byte[] alpha, Rectangle box, double stronger, string file)
    {
        int w = (int)Math.Round(box.Width * Scale * Density), h = (int)Math.Round(box.Height * Scale * Density);
        using (var whole = ToBitmap(alpha))
        using (var small = new Bitmap(w, h, PixelFormat.Format32bppArgb))
        {
            using (var graphics = Graphics.FromImage(small))
            using (var edges = new ImageAttributes())
            {
                edges.SetWrapMode(WrapMode.TileFlipXY);
                graphics.InterpolationMode = InterpolationMode.HighQualityBicubic;
                graphics.PixelOffsetMode = PixelOffsetMode.HighQuality;
                graphics.CompositingMode = CompositingMode.SourceCopy;
                graphics.DrawImage(whole, new Rectangle(0, 0, w, h), box.X, box.Y, box.Width, box.Height,
                                   GraphicsUnit.Pixel, edges);
            }
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++)
                    {
                    int alphaHere = Math.Min(255, (int)(small.GetPixel(x, y).A * stronger));
                    small.SetPixel(x, y, Color.FromArgb(alphaHere, 255, 255, 255));
                }
            small.Save(file);
        }
    }

    // Marks the space around a point up to the lines; gives nothing back but the mark.
    static void Fill(int startX, int startY, bool[] mask)
    {
        var next = new Stack<int>();
        next.Push(startY * width + startX);
        while (next.Count > 0)
        {
            int i = next.Pop();
            if (mask[i] || lines[i] > 110)
                continue;
            mask[i] = true;
            int x = i % width;
            if (x > 0) next.Push(i - 1);
            if (x < width - 1) next.Push(i + 1);
            if (i >= width) next.Push(i - width);
            if (i < width * (height - 1)) next.Push(i + width);
        }
    }

    // White lines at the density of the game: through points (dp of the block), a dot at the first one.
    static string SaveCallout(double[][] points, string file)
    {
        const double Margin = 5.0;
        double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
        foreach (var p in points)
        {
            x0 = Math.Min(x0, p[0]); x1 = Math.Max(x1, p[0]);
            y0 = Math.Min(y0, p[1]); y1 = Math.Max(y1, p[1]);
        }
        x0 = Math.Floor(x0 - Margin); y0 = Math.Floor(y0 - Margin);
        x1 = Math.Ceiling(x1 + Margin); y1 = Math.Ceiling(y1 + Margin);
        using (var picture = new Bitmap((int)((x1 - x0) * Density), (int)((y1 - y0) * Density), PixelFormat.Format32bppArgb))
        {
            using (var graphics = Graphics.FromImage(picture))
            using (var pen = new Pen(Color.White, (float)(1.8 * Density)))
            {
                graphics.SmoothingMode = SmoothingMode.AntiAlias;
                graphics.PixelOffsetMode = PixelOffsetMode.HighQuality;
                pen.LineJoin = LineJoin.Round;
                var path = new PointF[points.Length];
                for (int i = 0; i < path.Length; i++)
                    path[i] = new PointF((float)((points[i][0] - x0) * Density), (float)((points[i][1] - y0) * Density));
                graphics.DrawLines(pen, path);
                float r = (float)(3.3 * Density);
                graphics.FillEllipse(Brushes.White, path[0].X - r, path[0].Y - r, 2 * r, 2 * r);
            }
            picture.Save(file);
        }
        return "left: " + Number(x0) + "dp; top: " + Number(y0) + "dp; width: " + Number(x1 - x0) + "dp; height: " +
               Number(y1 - y0) + "dp;";
    }

    // The dashed ring of the dead zone, its radius 70 of the 80 pixels to the edge (GamepadLetter knows this share), and
    // the waves at the right grip.
    static void SaveMarks(string folder)
    {
        using (var ring = new Bitmap(160, 160, PixelFormat.Format32bppArgb))
        {
            using (var graphics = Graphics.FromImage(ring))
            using (var pen = new Pen(Color.White, 5.0f))
            {
                graphics.SmoothingMode = SmoothingMode.AntiAlias;
                graphics.PixelOffsetMode = PixelOffsetMode.HighQuality;
                for (int dash = 0; dash < 20; dash++)
                    graphics.DrawArc(pen, 10.0f, 10.0f, 140.0f, 140.0f, dash * 18.0f, 9.5f);
            }
            ring.Save(Path.Combine(folder, "DeadZone.png"));
        }
        using (var waves = new Bitmap(44, 116, PixelFormat.Format32bppArgb))
        {
            using (var graphics = Graphics.FromImage(waves))
            using (var pen = new Pen(Color.White, 6.5f))
            {
                graphics.SmoothingMode = SmoothingMode.AntiAlias;
                graphics.PixelOffsetMode = PixelOffsetMode.HighQuality;
                pen.StartCap = pen.EndCap = LineCap.Round;
                graphics.DrawCurve(pen, new[] { new PointF(5, 20), new PointF(14, 58), new PointF(5, 96) }, 0.8f);
                graphics.DrawCurve(pen, new[] { new PointF(26, 4), new PointF(39, 58), new PointF(26, 112) }, 0.8f);
            }
            waves.Save(Path.Combine(folder, "Waves.png"));
        }
    }

    static string PascalCase(string name)
    {
        var text = new StringBuilder();
        foreach (var word in name.Split('-'))
            text.Append(char.ToUpperInvariant(word[0])).Append(word.Substring(1));
        return text.ToString();
    }

    // buttons: "name:x,y,x,y ..." points inside the areas of every button. callouts: "name|WORDS|x,y x,y ..." from the
    // button to the end of the line under the words. sticks: the middles of both. All in pixels of the drawing.
    public static string Run(string source, string kind, string folder, bool isXbox, string buttons, string[] callouts,
                             double[] sticks)
    {
        var drawing = new Bitmap(source);
        width = drawing.Width;
        height = drawing.Height;
        lines = new byte[width * height];
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++)
                lines[y * width + x] = drawing.GetPixel(x, y).A;

        // The logos go; of the Xbox button only its plain ring stays.
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++)
                if (isXbox)
                {
                    double distance = Math.Sqrt((x - 731.5) * (x - 731.5) + (y - 274.5) * (y - 274.5));
                    if (distance < 50) lines[y * width + x] = 0;
                    else if (distance < 54) lines[y * width + x] = 255;
                }
                else if (x > 684 && x < 782 && y > 552 && y < 624)
                    lines[y * width + x] = 0;

        string own = Path.Combine(folder, kind);
        Directory.CreateDirectory(own);
        var all = new Rectangle(0, 0, width, height);
        Save(lines, all, 1.35, Path.Combine(own, "Lines.png"));

        // The wash inside the gamepad: everything the outside does not reach.
        var outside = new bool[width * height];
        Fill(0, 0, outside);
        var wash = new byte[width * height];
        for (int i = 0; i < wash.Length; i++)
            wash[i] = (byte)(outside[i] ? 0 : 255);
        Save(wash, all, 1.0, Path.Combine(own, "Wash.png"));

        string images = "Images/Gamepad/" + kind + "/";
        var layout = new StringBuilder();
        layout.AppendLine("            <div class=\"gamepad\" id=\"gamepad-" + kind.ToLowerInvariant() + "\">");
        layout.AppendLine("                <img class=\"wash\" src=\"" + images + "Wash.png\"/>");
        layout.AppendLine("                <img class=\"lines\" src=\"" + images + "Lines.png\"/>");

        foreach (var entry in buttons.Split(' '))
        {
            var parts = entry.Split(':');
            var points = Array.ConvertAll(parts[1].Split(','), int.Parse);
            var inside = new bool[width * height];
            for (int i = 0; i < points.Length; i += 2)
                Fill(points[i], points[i + 1], inside);

            var button = new byte[width * height];
            int x0 = width, y0 = height, x1 = 0, y1 = 0;
            for (int y = 0; y < height; y++)
                for (int x = 0; x < width; x++)
                {
                    int i = y * width + x;
                    if (inside[i])
                        button[i] = InsideAlpha;
                    bool isNear = false;
                    for (int dy = -OutlineReach; lines[i] > 0 && dy <= OutlineReach && !isNear; dy++)
                        for (int dx = -OutlineReach; dx <= OutlineReach && !isNear; dx++)
                        {
                            int nearX = x + dx, nearY = y + dy;
                            isNear = dx * dx + dy * dy <= OutlineReach * OutlineReach && nearX >= 0 && nearX < width &&
                                     nearY >= 0 && nearY < height && inside[nearY * width + nearX];
                        }
                    if (isNear)
                        button[i] = Math.Max(button[i], lines[i]);
                    if (button[i] > 0)
                    {
                        x0 = Math.Min(x0, x); x1 = Math.Max(x1, x);
                        y0 = Math.Min(y0, y); y1 = Math.Max(y1, y);
                    }
                }
            var box = Rectangle.FromLTRB(Math.Max(x0 - 3, 0), Math.Max(y0 - 3, 0), Math.Min(x1 + 4, width),
                                         Math.Min(y1 + 4, height));
            string file = PascalCase(parts[0]) + ".png";
            Save(button, box, 1.35, Path.Combine(own, file));
            layout.AppendLine("                <img class=\"part " + parts[0] + "\" src=\"" + images + file + "\"");
            layout.AppendLine("                    style=\"left: " + Number(Left + box.X * Scale) + "dp; top: " +
                              Number(Top + box.Y * Scale) + "dp; width: " + Number(box.Width * Scale) + "dp; height: " +
                              Number(box.Height * Scale) + "dp;\"/>");
        }

        foreach (var callout in callouts)
        {
            var parts = callout.Split('|');
            var points = Array.ConvertAll(parts[2].Split(' '), delegate(string text)
            {
                var pair = text.Split(',');
                return new[] { Left + int.Parse(pair[0]) * Scale, Top + int.Parse(pair[1]) * Scale };
            });
            string file = PascalCase(parts[0]) + "Callout.png";
            string place = SaveCallout(points, Path.Combine(own, file));
            var end = points[points.Length - 1];
            // Words at the left edge begin over the end of their line, the others end over it.
            bool isLeft = end[0] < BlockWidth * 0.25;
            double left = isLeft ? end[0] : end[0] - 200.0;
            layout.AppendLine("                <div class=\"call " + parts[0] + "\">");
            layout.AppendLine("                    <img src=\"" + images + file + "\"");
            layout.AppendLine("                        style=\"" + place + "\"/>");
            layout.AppendLine("                    <div class=\"caption" + (isLeft ? "" : " right") + "\" style=\"left: " +
                              Number(left) + "dp; top: " + Number(end[1] - 28.0) + "dp;\">" + parts[1] + "</div>");
            layout.AppendLine("                </div>");
        }

        for (int stick = 0; stick < 2; stick++)
        {
            layout.AppendLine("                <div class=\"stick\" style=\"left: " +
                              Number(Left + sticks[2 * stick] * Scale) + "dp; top: " +
                              Number(Top + sticks[2 * stick + 1] * Scale) + "dp;\"><img class=\"dead-zone\"");
            layout.AppendLine("                    src=\"Images/Gamepad/DeadZone.png\"/></div>");
        }
        layout.AppendLine("            </div>");
        SaveMarks(folder);
        return layout.ToString();
    }
}
'@

$folder = Join-Path (Get-Location) 'Assets/UI/Images/Gamepad'

$xboxButtons = 'left-stick:376,347,376,470 right-stick:915,547,915,670 dpad-up:550,550 dpad-down:550,680 ' +
    'dpad-left:480,618 dpad-right:620,618 north:1060,318 south:1055,493 west:960,409 east:1150,402 start:831,390 ' +
    'back:630,390 left-trigger:370,80 right-trigger:1090,80 left-shoulder:440,122 right-shoulder:1020,122'
$xboxCallouts = @(
    'left-shoulder|WEAPON WHEEL|262,152 200,90 -400,90', 'left-stick|MOVE|291,395 205,350 -400,350',
    'dpad-up|FLASHLIGHT|513,553 430,600 -400,600', 'dpad-down|LETTERS|525,697 440,762 -400,762',
    'start|PAUSE|831,380 831,-20 1055,-20',
    'right-trigger|FIRE|1150,75 1205,20 1853,20', 'north|NEXT WEAPON|1136,300 1205,240 1853,240',
    'south|JUMP|1132,508 1205,545 1853,545', 'right-stick|LOOK|997,650 1070,710 1853,710')

$playStationButtons = 'left-stick:521,562,521,680 right-stick:938,562,938,680 dpad-up:304,410 dpad-down:311,480 ' +
    'dpad-left:270,445 dpad-right:345,445 north:1118,357 south:1115,531 west:1013,448 east:1217,444 start:1047,312 ' +
    'back:410,312 left-trigger:350,85 right-trigger:1108,85 left-shoulder:300,170 right-shoulder:1158,170'
$playStationCallouts = @(
    'left-shoulder|WEAPON WHEEL|208,180 140,90 -400,90', 'dpad-up|FLASHLIGHT|264,365 205,330 -400,330',
    'dpad-down|LETTERS|272,490 240,520 -400,520', 'left-stick|MOVE|434,650 380,680 -400,680',
    'start|PAUSE|1031,288 1000,235 1000,-20 1224,-20',
    'right-trigger|FIRE|1205,105 1265,20 1853,20', 'north|NEXT WEAPON|1200,335 1275,240 1853,240',
    'south|JUMP|1198,545 1270,580 1853,580', 'right-stick|LOOK|1022,650 1090,710 1853,710')

$text = [GamepadPictures]::Run((Join-Path $Source 'XboxSeriesX_Diagram.png'), 'Xbox', $folder, $true, $xboxButtons,
                               $xboxCallouts, @(376, 425, 915, 625))
$text += [GamepadPictures]::Run((Join-Path $Source 'PS5_Diagram.png'), 'PlayStation', $folder, $false,
                                $playStationButtons, $playStationCallouts, @(521, 637, 938, 637))
if ($Layout -ne '') { [IO.File]::WriteAllText($Layout, $text) }
