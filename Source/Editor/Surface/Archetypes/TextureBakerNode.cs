// Copyright (c) Wojciech Figat. All rights reserved.
using System;
using FlaxEditor.Windows.Assets;
using FlaxEngine;
using FlaxEngine.GUI;
namespace FlaxEditor.Surface.Archetypes
{
    internal sealed class TextureBakerNode : SurfaceNode
    {
        public TextureBakerNode(uint id, VisjectSurfaceContext context, NodeArchetype arch, GroupArchetype group) : base(id, context, arch, group) { }
        public override void OnSurfaceLoaded(SurfaceNodeActions action)
        {
            base.OnSurfaceLoaded(action);
            new Button(8, 118, 264, 22) { Text = "Bake RGBA texture", Parent = this }.Clicked += () =>
            {
                if (Surface.Owner is MaterialWindow window) window.BakeTexture(this);
            };
        }
        internal static NodeArchetype Definition => new NodeArchetype
        {
            TypeID = 2095, Title = "Texture Baker", Flags = NodeFlags.MaterialGraph, Size = new Float2(280, 265),
            Description = "Packs procedural values into a linear RGBA mask. Bake in selected object UVs or on a flat 2D plane. With a target image assigned, the RGBA output samples the baked image; otherwise it evaluates the source inputs.",
            Create = (id, context, arch, group) => new TextureBakerNode(id, context, arch, group),
            DefaultValues = new object[] { Guid.Empty, 1024, 0, 0f, 0f, 0f, 1f, false },
            Elements = new[]
            {
                NodeElementArchetype.Factory.Asset(0, 0, 0, typeof(Texture)),
                NodeElementArchetype.Factory.Integer(90, 8, 1, -1, 16, 8192),
                NodeElementArchetype.Factory.ComboBox(90, 38, 180, 2, new[] { "Flat (no UV)", "UV 0", "UV 1", "UV 2", "UV 3" }),
                NodeElementArchetype.Factory.Input(7, "R", true, typeof(float), 0, 3),
                NodeElementArchetype.Factory.Input(8, "G", true, typeof(float), 1, 4),
                NodeElementArchetype.Factory.Input(9, "B", true, typeof(float), 2, 5),
                NodeElementArchetype.Factory.Input(10, "A", true, typeof(float), 3, 6),
                NodeElementArchetype.Factory.Output(7, "RGBA", typeof(Float4), 64),
            }
        };
    }
}
