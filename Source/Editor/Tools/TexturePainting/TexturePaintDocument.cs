// Copyright (c) Wojciech Figat. All rights reserved.
using System;
using FlaxEngine;
using FlaxEngine.Utilities;
using Object = FlaxEngine.Object;
namespace FlaxEditor.Tools
{
    /// <summary>A linear RGBA mask editing session. Source assets are changed only by Save.</summary>
    [HideInEditor]
    public sealed class TexturePaintDocument : IDisposable
    {
        [Flags]
        public enum Channels { Red = 1, Green = 2, Blue = 4, Alpha = 8, RGB = 7, RGBA = 15 }
        public readonly int Width, Height;
        public readonly Texture Preview;
        public byte[] Pixels { get; private set; }
        public bool Dirty { get; private set; }
        private byte[] _saved;
        private bool _disposed;
        public TexturePaintDocument(int width, int height, byte[] pixels = null)
        {
            if (width < 1 || height < 1 || width > 8192 || height > 8192 || (pixels != null && pixels.Length != width * height * 4)) throw new ArgumentException("Invalid RGBA mask dimensions.");
            Width = width; Height = height;
            Pixels = pixels == null ? new byte[width * height * 4] : (byte[])pixels.Clone();
            _saved = (byte[])Pixels.Clone();
            Preview = FlaxEngine.Content.CreateVirtualAsset<Texture>();
            Upload();
        }
        public void Replace(byte[] pixels)
        {
            if (_disposed) return;
            if (pixels == null || pixels.Length != Pixels.Length) throw new ArgumentException("Invalid mask data.");
            Pixels = (byte[])pixels.Clone(); Dirty = true; Upload();
        }
        public void Discard() { Replace(_saved); Dirty = false; }
        public void Fill(Color color, Channels channels)
        {
            var target = new[] { color.R, color.G, color.B, color.A };
            for (int i = 0; i < Pixels.Length; i++)
                if (((int)channels & (1 << (i % 4))) != 0) Pixels[i] = (byte)Math.Round(Mathf.Saturate(target[i % 4]) * 255);
            Dirty = true; Upload();
        }
        public void MarkSaved() { _saved = (byte[])Pixels.Clone(); Dirty = false; }
        public void Upload()
        {
            if (_disposed) return;
            var data = new TextureBase.InitData
            {
                Width = Width, Height = Height, ArraySize = 1, Format = PixelFormat.R8G8B8A8_UNorm,
                GenerateMips = true, GenerateMipsLinear = true,
                Mips = new[] { new TextureBase.InitData.MipData { Data = Pixels, RowPitch = Width * 4, SlicePitch = Width * Height * 4 } }
            };
            Preview.Init(ref data);
        }
        private static bool Finite(Float3 value) => float.IsFinite(value.X) && float.IsFinite(value.Y) && float.IsFinite(value.Z);
        private static float Cross(Float2 a, Float2 b) => a.X * b.Y - a.Y * b.X;
        /// <summary>Paints one UV triangle using a world-space spherical brush. Unselected channels are preserved.</summary>
        public bool PaintTriangle(Float3 a, Float3 b, Float3 c, Float2 ta, Float2 tb, Float2 tc, Float3 center, float radius, Color color, float strength, float falloff, Channels channels)
        {
            if (_disposed || channels == 0 || radius <= 0 || !float.IsFinite(radius) || !Finite(a) || !Finite(b) || !Finite(c) || !Finite(center) || !float.IsFinite(ta.X) || !float.IsFinite(ta.Y) || !float.IsFinite(tb.X) || !float.IsFinite(tb.Y) || !float.IsFinite(tc.X) || !float.IsFinite(tc.Y)) return false;
            var min = Float3.Min(a, Float3.Min(b, c)); var max = Float3.Max(a, Float3.Max(b, c));
            var nearest = Float3.Clamp(center, min, max);
            if ((nearest - center).LengthSquared > radius * radius) return false;
            ta *= new Float2(Width, Height); tb *= new Float2(Width, Height); tc *= new Float2(Width, Height);
            var ab = tb - ta; var ac = tc - ta; float determinant = Cross(ab, ac);
            if (!float.IsFinite(determinant) || Math.Abs(determinant) < .00001f) return false;
            int x0 = Math.Max(0, (int)Math.Floor(Math.Min(ta.X, Math.Min(tb.X, tc.X))));
            int y0 = Math.Max(0, (int)Math.Floor(Math.Min(ta.Y, Math.Min(tb.Y, tc.Y))));
            int x1 = Math.Min(Width - 1, (int)Math.Ceiling(Math.Max(ta.X, Math.Max(tb.X, tc.X))));
            int y1 = Math.Min(Height - 1, (int)Math.Ceiling(Math.Max(ta.Y, Math.Max(tb.Y, tc.Y))));
            // Restrict work to the UV projection of the brush sphere, rather than scanning
            // a whole triangle (large surfaces can cover an entire texture).
            var wb = b - a; var wc = c - a;
            float bb = Float3.Dot(wb, wb), cc = Float3.Dot(wc, wc), bc = Float3.Dot(wb, wc);
            float gram = bb * cc - bc * bc;
            if (gram < .00000001f) return false;
            var gradientB = (wb * cc - wc * bc) / gram;
            var gradientC = (wc * bb - wb * bc) / gram;
            var brushUV = ta + ab * Float3.Dot(center - a, gradientB) + ac * Float3.Dot(center - a, gradientC);
            float rx = radius * (gradientB * ab.X + gradientC * ac.X).Length;
            float ry = radius * (gradientB * ab.Y + gradientC * ac.Y).Length;
            x0 = Math.Max(x0, (int)Math.Floor(brushUV.X - rx)); x1 = Math.Min(x1, (int)Math.Ceiling(brushUV.X + rx));
            y0 = Math.Max(y0, (int)Math.Floor(brushUV.Y - ry)); y1 = Math.Min(y1, (int)Math.Ceiling(brushUV.Y + ry));
            bool changed = false;
            float[] target = { color.R, color.G, color.B, color.A };
            for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++)
            {
                var d = new Float2(x + .5f, y + .5f) - ta;
                float v = Cross(d, ac) / determinant, w = Cross(ab, d) / determinant, u = 1 - v - w;
                if (u < 0 || v < 0 || w < 0) continue;
                float distance = (a * u + b * v + c * w - center).Length / radius;
                if (distance > 1) continue;
                float weight = Mathf.Saturate(strength) * (falloff <= .0001f ? 1 : Mathf.Saturate((1 - distance) / falloff));
                int offset = (y * Width + x) * 4;
                for (int channel = 0; channel < 4; channel++)
                {
                    if (((int)channels & (1 << channel)) == 0) continue;
                    byte value = (byte)Math.Round(Mathf.Lerp(Pixels[offset + channel], Mathf.Saturate(target[channel]) * 255, weight));
                    if (value != Pixels[offset + channel]) { Pixels[offset + channel] = value; changed = true; }
                }
            }
            Dirty |= changed;
            return changed;
        }
        public void Dispose() { if (_disposed) return; _disposed = true; Object.Destroy(Preview); Pixels = _saved = null; }
    }
    internal sealed class TexturePaintStroke : IUndoAction
    {
        private TexturePaintDocument _document;
        private byte[] _before, _after;
        public TexturePaintStroke(TexturePaintDocument document, byte[] before) { _document = document; _before = before; _after = (byte[])document.Pixels.Clone(); }
        public string ActionString => "Paint texture mask";
        public void Do() => _document?.Replace(_after);
        public void Undo() => _document?.Replace(_before);
        public void Dispose() { _document = null; _before = _after = null; }
    }
}
