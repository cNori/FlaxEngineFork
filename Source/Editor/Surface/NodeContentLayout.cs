// Copyright (c) Wojciech Figat. All rights reserved.
using System;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.CompilerServices;
using FlaxEditor.Surface.Elements;
using FlaxEngine;
using FlaxEngine.GUI;

namespace FlaxEditor.Surface
{
    /// <summary>
    /// Measured node layout policy. Field providers (including reflected native
    /// definitions) create ordinary controls and sockets; this policy arranges them.
    /// No positions or dimensions are part of the compiled graph contract.
    /// </summary>
    public sealed class NodeContentLayout
    {
        /// <summary>Minimum body width, excluding the node margins.</summary>
        public float MinimumWidth = 150;

        private sealed class Placement
        {
            public Float2 Origin;
            public Float2 Size;
        }

        private sealed class State
        {
            public bool Applying;
            public readonly ConditionalWeakTable<Control, Placement> Placements = new ConditionalWeakTable<Control, Placement>();
        }

        private static readonly ConditionalWeakTable<SurfaceNode, State> States = new ConditionalWeakTable<SurfaceNode, State>();

        internal static bool IsApplying(SurfaceNode node) => States.TryGetValue(node, out var state) && state.Applying;

        /// <summary>Measures and arranges the node's currently visible fields.</summary>
        public void Arrange(SurfaceNode node)
        {
            if (node.Surface == null)
                return;
            var state = States.GetValue(node, _ => new State());
            if (state.Applying)
                return;
            state.Applying = true;
            try
            {
                var boxes = node.GetBoxes().ToArray();
                var editors = new HashSet<Control>();
                foreach (var input in boxes.OfType<InputBox>())
                {
                    var editor = input.DefaultValueEditor;
                    if (editor == null)
                        continue;
                    editors.Add(editor);
                    editor.Visible = input.Visible && !input.HasAnyConnection;
                }
                var fields = node.Children.Where(c => c.Visible && !(c is Box) && !editors.Contains(c)).ToArray();
                foreach (var field in fields)
                    state.Placements.GetValue(field, c => new Placement { Origin = c.Location, Size = c.Size });
                // Preserve declarative property rows (eg. XYZ controls, checkbox +
                // label, texture picker + options), without their absolute padding.
                var rows = fields.GroupBy(c => state.Placements.GetValue(c, _ => new Placement()).Origin.Y)
                    .OrderBy(g => g.Key).ToArray();
                var font = Style.Current.FontMedium;
                float width = Mathf.Max(MinimumWidth, Style.Current.FontLarge.MeasureText(node.Title).X * Constants.NodeHeaderTextScale + 40);
                foreach (var row in rows)
                    width = Mathf.Max(width, row.Max(c => state.Placements.GetValue(c, _ => new Placement()).Origin.X + state.Placements.GetValue(c, _ => new Placement()).Size.X));
                foreach (var box in boxes.Where(b => b.Visible))
                {
                    float measured = font.MeasureText(box.Text ?? string.Empty).X + Constants.BoxRowHeight + 20;
                    if (box is InputBox input && input.DefaultValueEditor?.Visible == true)
                        measured += input.DefaultValueEditor.Width + 8;
                    width = Mathf.Max(width, measured);
                }
                var positions = new List<(Control Control, float X, float Y)>();
                float y = Constants.NodeHeaderHeight + Constants.NodeMarginY;
                foreach (var output in boxes.Where(b => b.Visible && b.IsOutput).OrderBy(b => b.Archetype.Position.Y).ThenBy(b => b.ID))
                {
                    positions.Add((output, -1, y));
                    y += Constants.LayoutOffsetY;
                }
                foreach (var row in rows)
                {
                    foreach (var field in row)
                    {
                        var original = state.Placements.GetValue(field, _ => new Placement());
                        positions.Add((field, original.Origin.X, y));
                    }
                    y += Mathf.Max(Constants.BoxRowHeight, row.Max(c => state.Placements.GetValue(c, _ => new Placement()).Size.Y)) + 5;
                }
                foreach (var input in boxes.Where(b => b.Visible && !b.IsOutput).OrderBy(b => b.Archetype.Position.Y).ThenBy(b => b.ID))
                {
                    positions.Add((input, Constants.NodeMarginX, y));
                    float height = input is InputBox socket && socket.DefaultValueEditor?.Visible == true ? Mathf.Max(input.Height, socket.DefaultValueEditor.Height) : input.Height;
                    y += height + 5;
                }
                node.Resize(width, Mathf.Max(Constants.BoxRowHeight, y - Constants.NodeHeaderHeight - Constants.NodeMarginY - 5));
                // Resize's legacy right-edge positioning uses authored Y positions;
                // apply the measured rows afterward without mutating archetypes.
                foreach (var position in positions)
                {
                    position.Control.Location = new Float2(position.X < 0 ? node.Width - Constants.NodeMarginX - position.Control.Width : position.X, position.Y);
                    if (position.Control is InputBox input && input.DefaultValueEditor?.Visible == true)
                        input.DefaultValueEditor.Location = new Float2(input.Right + 8 + font.MeasureText(input.Text ?? string.Empty).X, input.Y);
                }
            }
            finally
            {
                state.Applying = false;
            }
        }
    }
}
