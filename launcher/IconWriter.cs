// Small programmatic CD jewel for the Windows launcher. No retail icon input.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;

internal static class IconWriter {
    static byte[] Face(int size, Color rim, Color shell) {
        using (var bmp = new Bitmap(size, size))
        using (var g = Graphics.FromImage(bmp))
        using (var fill = new LinearGradientBrush(new Rectangle(0, 0, 64, 64), shell, rim, 60f))
        using (var paper = new SolidBrush(Color.FromArgb(255, 233, 174)))
        using (var dark = new SolidBrush(shell))
        using (var band = new Pen(shell, 2.2f))
        using (var bytes = new MemoryStream()) {
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.ScaleTransform(size / 64f, size / 64f);
            g.FillEllipse(fill, 1, 1, 62, 62);
            g.FillEllipse(paper, 6, 6, 52, 52);
            g.FillPie(fill, 8, 8, 48, 48, -43, 33);
            g.FillPie(fill, 8, 8, 48, 48, 137, 33);
            g.DrawEllipse(band, 22, 22, 20, 20);
            g.FillEllipse(paper, 23, 23, 18, 18);
            g.FillEllipse(dark, 27, 27, 10, 10);
            bmp.Save(bytes, ImageFormat.Png);
            return bytes.ToArray();
        }
    }
    static void Main(string[] args) {
        int[] sizes = { 16, 24, 32, 48, 64, 128, 256 };
        var frames = new List<byte[]>();
        using (var writer = new BinaryWriter(File.Open(args[0], FileMode.CreateNew))) {
            writer.Write((ushort)0); writer.Write((ushort)1); writer.Write((ushort)sizes.Length);
            int offset = 6 + 16 * sizes.Length;
            foreach (int size in sizes) {
                var frame = Face(size, ColorTranslator.FromHtml(args[1]), ColorTranslator.FromHtml(args[2]));
                writer.Write((byte)size); writer.Write((byte)size);
                writer.Write((ushort)0);
                writer.Write((ushort)1); writer.Write((ushort)32);
                writer.Write(frame.Length); writer.Write(offset);
                offset += frame.Length;
                frames.Add(frame);
            }
            foreach (byte[] frame in frames) writer.Write(frame);
        }
    }
}
