// Copyright (c) Wojciech Figat. All rights reserved.
using System;
using FlaxEditor.Surface.Elements;
using FlaxEngine;

namespace FlaxEditor.Surface.Archetypes
{
    /// <summary>Blender 4.2 Noise Texture sockets and dimensional controls.</summary>
    internal sealed class NoiseTextureNode : SurfaceNode
    {
        public NoiseTextureNode(uint id, VisjectSurfaceContext context, NodeArchetype archetype, GroupArchetype group)
        : base(id, context, archetype, group)
        {
        }

        public override void OnSurfaceLoaded(SurfaceNodeActions action)
        {
            base.OnSurfaceLoaded(action);
            UpdateLayout();
        }

        public override void OnValuesChanged()
        {
            base.OnValuesChanged();
            UpdateLayout();
        }

        public override void ConnectionTick(Box box)
        {
            base.ConnectionTick(box);
            UpdateLayout();
        }

        private void UpdateLayout()
        {
            if (Values.Length != 12 || GetBox(10) == null)
                return;
            int dimensions = Mathf.Clamp((int)Values[0], 0, 2);
            int type = Mathf.Clamp((int)Values[1], 0, 4);
            int row = 3;
            for (int id = 0; id <= 8; id++)
            {
                bool visible = id == 0 ? dimensions != 0 : id == 1 ? dimensions == 0 :
                    id == 7 ? type >= 2 : id == 8 ? type >= 3 : true;
                var input = (InputBox)GetBox(id);
                input.Visible = visible;
                if (visible)
                    input.Y = global::FlaxEditor.Surface.Constants.NodeMarginY + global::FlaxEditor.Surface.Constants.NodeHeaderHeight + row++ * global::FlaxEditor.Surface.Constants.LayoutOffsetY;
                if (input.DefaultValueEditor != null)
                    input.DefaultValueEditor.Visible = visible && !input.HasAnyConnection;
            }
            Resize(250, row * global::FlaxEditor.Surface.Constants.LayoutOffsetY);
        }

        // Values: dimensions (0=1D), type, normalize, vector, W, scale, detail,
        // roughness, lacunarity, distortion, offset, gain. Socket IDs are stable.
        internal static readonly NodeArchetype Definition = new NodeArchetype
        {
            TypeID = 43,
            Title = "Noise Texture",
            AlternativeTitles = new[] { "Blender Noise", "fBM", "Fractal Noise", "Musgrave" },
            Description = "Blender 4.2 gradient Noise Texture with 1D, 2D and 3D coordinates, five fractal types and Fac/Color outputs. Connect Vector for spatial noise; 1D uses W. Normalize affects fBM only.",
            Flags = NodeFlags.MaterialGraph,
            Size = new Float2(250, 285),
            DefaultValues = new object[] { 2, 0, true, Float3.Zero, 0.0f, 5.0f, 2.0f, 0.5f, 2.0f, 0.0f, 0.0f, 1.0f },
            Create = (id, context, archetype, group) => new NoiseTextureNode(id, context, archetype, group),
            Elements = new[]
            {
                NodeElementArchetype.Factory.ComboBox(0, 0, 250, 0, new[] { "1D", "2D", "3D" }),
                NodeElementArchetype.Factory.ComboBox(0, 24, 250, 1, new[] { "fBM", "Multifractal", "Hetero Terrain", "Hybrid Multifractal", "Ridged Multifractal" }),
                NodeElementArchetype.Factory.Bool(0, 50, 2),
                NodeElementArchetype.Factory.Text(24, 50, "Normalize (fBM)"),
                NodeElementArchetype.Factory.Input(3, "Vector", true, typeof(Float3), 0, 3),
                NodeElementArchetype.Factory.Input(4, "W", true, typeof(float), 1, 4),
                NodeElementArchetype.Factory.Input(5, "Scale", true, typeof(float), 2, 5),
                NodeElementArchetype.Factory.Input(6, "Detail", true, typeof(float), 3, 6),
                NodeElementArchetype.Factory.Input(7, "Roughness", true, typeof(float), 4, 7),
                NodeElementArchetype.Factory.Input(8, "Lacunarity", true, typeof(float), 5, 8),
                NodeElementArchetype.Factory.Input(9, "Distortion", true, typeof(float), 6, 9),
                NodeElementArchetype.Factory.Input(10, "Offset", true, typeof(float), 7, 10),
                NodeElementArchetype.Factory.Input(11, "Gain", true, typeof(float), 8, 11),
                NodeElementArchetype.Factory.Output(3, "Fac", typeof(float), 9),
                NodeElementArchetype.Factory.Output(4, "Color", typeof(Float3), 10),
            },
        };
    }
}
