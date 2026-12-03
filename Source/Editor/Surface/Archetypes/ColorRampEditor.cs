// Copyright (c) Wojciech Figat. All rights reserved.
using System;
using System.Collections.Generic;
using System.Linq;
using FlaxEditor.GUI.Input;
using FlaxEngine;
using FlaxEngine.GUI;
using JsonSerializer = FlaxEngine.Json.JsonSerializer;

namespace FlaxEditor.Surface.Archetypes
{
    /// <summary>Inline editor for the serialized Blender ramp; drag previews commit once on release.</summary>
    internal sealed class ColorRampEditor : ContainerControl
    {
        private readonly Action<string> _apply;
        private readonly List<BlenderCurveNode.Stop> _stops = new List<BlenderCurveNode.Stop>();
        private readonly Canvas _canvas;
        private readonly Button _add, _remove;
        private readonly IntValueBox _index;
        private readonly FloatValueBox _position, _alpha;
        private readonly ColorValueBox _color;
        private readonly Label _count;
        private readonly Color[] _samples = new Color[256];
        private BlenderCurveNode.Stop _selected;
        private bool _updating, _canEdit = true;
        private string _json;
        private int _interpolation, _mode, _hue;
        internal int SelectedIndex => _stops.IndexOf(_selected);
        internal int StopCount => _stops.Count;

        internal ColorRampEditor(Action<string> apply) : base(8, 80, 320, 138)
        {
            _apply = apply;
            _add = new Button(0, 0, 24, 22) { Text = "+", TooltipText = "Add a stop after the selected stop", Parent = this };
            _remove = new Button(28, 0, 24, 22) { Text = "−", TooltipText = "Remove selected stop (Delete). Keep at least two stops.", Parent = this };
            var flip = new Button(60, 0, 48, 22) { Text = "Flip", TooltipText = "Reverse the ramp", Parent = this };
            var reset = new Button(112, 0, 56, 22) { Text = "Reset", TooltipText = "Reset stops to black and white", Parent = this };
            new Label(178, 0, 32, 22) { Text = "Stop", Parent = this };
            _index = new IntValueBox(0, 212, 0, 52, 0, 31) { Parent = this };
            _count = new Label(270, 0, 50, 22) { Parent = this, HorizontalAlignment = TextAlignment.Near };
            _canvas = new Canvas(this) { Bounds = new Rectangle(0, 30, 320, 48), Parent = this, AutoFocus = true,
                TooltipText = "Click the gradient to add a stop. Drag a handle to move it. Double-click a handle to edit its colour. Escape cancels a drag." };
            new Label(0, 84, 55, 22) { Text = "Position", Parent = this, HorizontalAlignment = TextAlignment.Near };
            _position = new FloatValueBox(0, 58, 84, 96, 0, 1, .001f) { Parent = this };
            new Label(178, 84, 42, 22) { Text = "Alpha", Parent = this, HorizontalAlignment = TextAlignment.Near };
            _alpha = new FloatValueBox(1, 224, 84, 96, 0, 1, .001f) { Parent = this };
            _color = new ColorValueBox(Color.Black, 0, 112) { Width = 320, Height = 22, Parent = this, UseDynamicEditing = true };
            _add.Clicked += () => AddStop();
            _remove.Clicked += () => RemoveStop();
            flip.Clicked += Flip;
            reset.Clicked += Reset;
            _index.ValueChanged += () => { if (!_updating) Select(_index.Value); };
            _position.ValueChanged += ChangePosition;
            _position.SlidingEnd += ChangePosition;
            _alpha.ValueChanged += ChangeAlpha;
            _alpha.SlidingEnd += ChangeAlpha;
            _color.ValueChanged += () => { if (!_updating) SetColor(_color.Value, !_color.IsSliding); };
        }

        internal void Load(string json, int interpolation, int mode, int hue)
        {
            _interpolation = interpolation; _mode = mode; _hue = hue;
            if (_json != json || _stops.Count == 0)
            {
                int selected = SelectedIndex;
                BlenderCurveNode.RampData data = null;
                try { data = JsonSerializer.Deserialize<BlenderCurveNode.RampData>(json); } catch { }
                _stops.Clear();
                foreach (var stop in data?.Stops ?? new BlenderCurveNode.RampData().Stops)
                    if (stop != null && _stops.Count < 32)
                        _stops.Add(new BlenderCurveNode.Stop { Position = float.IsNaN(stop.Position) ? 0 : Mathf.Saturate(stop.Position), Color = stop.Color });
                if (_stops.Count == 0) _stops.AddRange(new BlenderCurveNode.RampData().Stops);
                Sort();
                _selected = _stops[System.Math.Clamp(selected, 0, _stops.Count - 1)];
                _json = json;
            }
            Refresh();
        }

        private void Sort()
        {
            var sorted = _stops.OrderBy(s => s.Position).ToArray(); // Stable ordering matches coincident stops in the shader.
            _stops.Clear(); _stops.AddRange(sorted);
        }

        internal void SetCanEdit(bool canEdit)
        {
            _canEdit = canEdit;
            foreach (var child in Children) child.Enabled = canEdit;
            Refresh();
        }

        internal void Select(int index)
        {
            if (_stops.Count == 0) return;
            _selected = _stops[System.Math.Clamp(index, 0, _stops.Count - 1)];
            Refresh();
        }

        internal bool AddStop(float? position = null, bool commit = true)
        {
            if (!_canEdit || _stops.Count >= 32) return false;
            int index = SelectedIndex;
            float p = position ?? (index >= 0 && index < _stops.Count - 1 ? (_selected.Position + _stops[index + 1].Position) * .5f :
                index > 0 ? (_stops[index - 1].Position + _selected.Position) * .5f : .5f);
            p = Mathf.Saturate(p);
            var stop = new BlenderCurveNode.Stop { Position = p, Color = Evaluate(p) };
            _stops.Add(stop); _selected = stop; Sort(); Refresh();
            if (commit) Commit();
            return true;
        }

        internal void RemoveStop()
        {
            if (!_canEdit || _stops.Count <= 2 || _selected == null) return;
            int index = SelectedIndex; _stops.Remove(_selected); _selected = _stops[System.Math.Min(index, _stops.Count - 1)];
            Refresh(); Commit();
        }

        internal void SetPosition(float position, bool commit = true)
        {
            if (!_canEdit || _selected == null || float.IsNaN(position)) return;
            _selected.Position = Mathf.Saturate(position); Sort(); Refresh();
            if (commit) Commit();
        }

        internal void SetColor(Color color, bool commit = true)
        {
            if (!_canEdit || _selected == null) return;
            _selected.Color = color; Refresh();
            if (commit) Commit();
        }

        private void ChangePosition()
        {
            if (!_updating) SetPosition(_position.Value, !_position.IsSliding);
        }

        private void ChangeAlpha()
        {
            if (_updating || _selected == null) return;
            var color = _selected.Color; color.A = _alpha.Value; SetColor(color, !_alpha.IsSliding);
        }

        internal void Flip()
        {
            if (!_canEdit) return;
            _stops.Reverse(); foreach (var stop in _stops) stop.Position = 1 - stop.Position;
            Sort(); Refresh(); Commit();
        }

        internal void Reset()
        {
            if (!_canEdit) return;
            _stops.Clear(); _stops.AddRange(new BlenderCurveNode.RampData().Stops); _selected = _stops[0]; Refresh(); Commit();
        }

        private void Commit()
        {
            if (_canEdit) _apply(JsonSerializer.Serialize(new BlenderCurveNode.RampData { Stops = _stops.ToArray() }));
        }

        private void Cancel()
        {
            var json = _json; _json = null; Load(json, _interpolation, _mode, _hue);
        }

        private void Refresh()
        {
            _updating = true;
            try
            {
                if (_selected != null)
                {
                    _index.MaxValue = _stops.Count - 1; _index.Value = SelectedIndex;
                    _position.Value = _selected.Position; _color.Value = _selected.Color; _alpha.Value = _selected.Color.A;
                }
                _count.Text = "/ " + _stops.Count;
                _add.Enabled = _canEdit && _stops.Count < 32;
                _remove.Enabled = _canEdit && _stops.Count > 2;
                for (int i = 0; i < _samples.Length; i++) _samples[i] = Evaluate(i / (float)(_samples.Length - 1));
            }
            finally { _updating = false; }
        }

        // Same endpoint, interpolation and hue rules as BU_Ramp in BlenderUtility.hlsl.
        internal Color Evaluate(float x)
        {
            if (_stops.Count == 0) return Color.Black;
            if (x <= _stops[0].Position) return _stops[0].Color;
            for (int i = 1; i < _stops.Count; i++)
            {
                if (x >= _stops[i].Position) continue;
                var a = _stops[i - 1].Color; var b = _stops[i].Color;
                float t = Mathf.Saturate((x - _stops[i - 1].Position) / Mathf.Max(_stops[i].Position - _stops[i - 1].Position, 1e-20f));
                if (_interpolation == 1) return a;
                if (_interpolation == 2) t = t * t * (3 - 2 * t);
                if (_mode != 0)
                {
                    var ca = Separate(a); var cb = Separate(b); float d = cb.X - ca.X;
                    if (_hue == 0) d = d > .5f ? d - 1 : d < -.5f ? d + 1 : d;
                    if (_hue == 1) d = d >= 0 ? (d < .5f ? d - 1 : d) : (d > -.5f ? d + 1 : d);
                    if (_hue == 2 && d > 0) d -= 1;
                    if (_hue == 3 && d < 0) d += 1;
                    var c = Float3.Lerp(ca, cb, t); c.X = Frac(ca.X + d * t);
                    return Combine(c, Mathf.Lerp(a.A, b.A, t));
                }
                var previous = _stops[System.Math.Max(0, i - 2)].Color; var following = _stops[System.Math.Min(_stops.Count - 1, i + 1)].Color;
                if (_interpolation == 3) return .5f * (2 * a + ((-1f * previous) + b) * t + (2 * previous - 5 * a + 4 * b - following) * t * t + ((-1f * previous) + 3 * a - 3 * b + following) * t * t * t);
                if (_interpolation == 4) return (previous * (1 - t) * (1 - t) * (1 - t) + a * (3 * t * t * t - 6 * t * t + 4) + b * (-3 * t * t * t + 3 * t * t + 3 * t + 1) + following * t * t * t) / 6;
                return Color.Lerp(a, b, t);
            }
            return _stops[_stops.Count - 1].Color;
        }

        private static float Frac(float x) => x - Mathf.Floor(x);
        private Float3 Separate(Color c)
        {
            float hi = Mathf.Max(c.R, c.G, c.B), lo = Mathf.Min(c.R, c.G, c.B), d = hi - lo, h = 0;
            if (d != 0) { h = hi == c.R ? (c.G - c.B) / d : hi == c.G ? 2 + (c.B - c.R) / d : 4 + (c.R - c.G) / d; h = Frac(h / 6); }
            if (_mode == 1) return new Float3(h, hi != 0 ? d / hi : 0, hi);
            float l = (hi + lo) * .5f, denominator = 1 - Mathf.Abs(2 * l - 1);
            return new Float3(h, d == 0 || denominator == 0 ? 0 : d / denominator, l);
        }

        private Color Combine(Float3 c, float alpha)
        {
            float Hue(float offset) => Mathf.Saturate(Mathf.Abs(Frac(c.X + offset) * 6 - 3) - 1);
            float Channel(float hue) => _mode == 1 ? c.Z * Mathf.Lerp(1, hue, c.Y) : c.Z + (hue - .5f) * (1 - Mathf.Abs(2 * c.Z - 1)) * c.Y;
            return new Color(Channel(Hue(0)), Channel(Hue(2f / 3)), Channel(Hue(1f / 3)), alpha);
        }

        private sealed class Canvas : Control
        {
            private readonly ColorRampEditor _editor;
            private bool _dragging;
            internal Canvas(ColorRampEditor editor) { _editor = editor; }
            private float Position(float x) => Mathf.Saturate((x - 6) / (Width - 12));
            private float X(BlenderCurveNode.Stop stop) => 6 + stop.Position * (Width - 12);
            private int Hit(Float2 point)
            {
                if (point.Y < 25) return -1;
                int selected = _editor.SelectedIndex;
                if (selected >= 0 && Mathf.Abs(point.X - X(_editor._stops[selected])) <= 7) return selected;
                for (int i = _editor._stops.Count - 1; i >= 0; i--) if (Mathf.Abs(point.X - X(_editor._stops[i])) <= 7) return i;
                return -1;
            }
            public override void Draw()
            {
                var bounds = new Rectangle(6, 0, Width - 12, 28);
                for (float x = 6; x < Width - 6; x += 2)
                {
                    var c = _editor._samples[(int)(Position(x + 1) * 255)];
                    if (!Graphics.GammaColorSpace) c = c.ToSRgb();
                    for (int y = 0; y < 28; y += 7)
                    {
                        float grey = (((int)(x - 6) / 7 + y / 7) & 1) == 0 ? .25f : .48f;
                        var mixed = Color.Lerp(new Color(grey, grey, grey), new Color(c.R, c.G, c.B), Mathf.Saturate(c.A));
                        Render2D.FillRectangle(new Rectangle(x, y, Mathf.Min(2, Width - 6 - x), 7), mixed);
                    }
                }
                Render2D.DrawRectangle(bounds, Style.Current.BorderNormal);
                void Stop(int i)
                {
                    var stop = _editor._stops[i]; float x = X(stop);
                    var rect = new Rectangle(x - 6, 30, 12, 16); var color = stop.Color;
                    if (!Graphics.GammaColorSpace) color = color.ToSRgb(); color.A = 1;
                    Render2D.FillRectangle(rect, i == _editor.SelectedIndex ? Color.White : Color.Black);
                    Render2D.FillRectangle(new Rectangle(x - 4, 33, 8, 11), color);
                    Render2D.DrawLine(new Float2(x, 28), new Float2(x, 32), Color.White);
                }
                for (int i = 0; i < _editor._stops.Count; i++) if (i != _editor.SelectedIndex) Stop(i);
                if (_editor.SelectedIndex >= 0) Stop(_editor.SelectedIndex);
                base.Draw();
            }
            public override bool OnMouseDown(Float2 point, MouseButton button)
            {
                if (button != MouseButton.Left || !_editor._canEdit) return base.OnMouseDown(point, button);
                int hit = Hit(point);
                if (hit >= 0) _editor.Select(hit);
                else if (point.Y > 28 || !_editor.AddStop(Position(point.X), false)) return true;
                Focus(); _dragging = true; StartMouseCapture(); return true;
            }
            public override void OnMouseMove(Float2 point)
            {
                if (_dragging) _editor.SetPosition(Position(point.X), false);
                base.OnMouseMove(point);
            }
            public override bool OnMouseUp(Float2 point, MouseButton button)
            {
                if (button == MouseButton.Left && _dragging) { _dragging = false; EndMouseCapture(); _editor.Commit(); return true; }
                return base.OnMouseUp(point, button);
            }
            public override void OnEndMouseCapture()
            {
                if (_dragging) { _dragging = false; _editor.Commit(); }
                base.OnEndMouseCapture();
            }
            public override bool OnMouseDoubleClick(Float2 point, MouseButton button)
            {
                if (button == MouseButton.Left && Hit(point) >= 0)
                {
                    _editor.Select(Hit(point)); _editor._color.OnMouseDown(Float2.Zero, button); _editor._color.OnMouseUp(Float2.Zero, button); return true;
                }
                return base.OnMouseDoubleClick(point, button);
            }
            public override bool OnKeyDown(KeyboardKeys key)
            {
                if (key == KeyboardKeys.Escape && _dragging) { _dragging = false; EndMouseCapture(); _editor.Cancel(); return true; }
                if (key == KeyboardKeys.Delete || key == KeyboardKeys.Backspace) { _editor.RemoveStop(); return true; }
                if (key == KeyboardKeys.ArrowLeft || key == KeyboardKeys.ArrowRight) { _editor.SetPosition(_editor._selected.Position + (key == KeyboardKeys.ArrowLeft ? -.001f : .001f)); return true; }
                return base.OnKeyDown(key);
            }
        }
    }
}
