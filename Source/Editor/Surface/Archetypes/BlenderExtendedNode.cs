// Copyright (c) Wojciech Figat. All rights reserved.
using System;
using System.Runtime.CompilerServices;
using FlaxEngine.GUI;
using FlaxEditor.Surface.Elements;
using FlaxEngine;
using FlaxEditor.Scripting;
namespace FlaxEditor.Surface.Archetypes
{
internal sealed class BlenderExtendedNode : SurfaceNode
{
    internal BlenderExtendedNode(uint id, VisjectSurfaceContext context, NodeArchetype arch, GroupArchetype group)
        : base(id, context, arch, group)
    {
    }
    public override void OnSurfaceLoaded(SurfaceNodeActions action)
    {
        base.OnSurfaceLoaded(action);
        Refresh();
    }
    public override void OnValuesChanged()
    {
        base.OnValuesChanged();
        Refresh();
    }
    public override void OnSurfaceCanEditChanged(bool canEdit)
    {
        base.OnSurfaceCanEditChanged(canEdit);
        Refresh();
    }
    public override void Update(float deltaTime)
    {
        base.Update(deltaTime);
        var pipeline = Renderer.GetPipeline();
        int version = pipeline != null ? (int)pipeline.GetMaterialInputSupportVersion() : 0;
        if (pipeline != _pipeline || version != _version)
        {
            _pipeline = pipeline;
            _version = version;
            Refresh();
        }
    }
    private sealed class SupportTooltip { public string Text; }
    private readonly ConditionalWeakTable<Control, SupportTooltip> _supportTooltips = new ConditionalWeakTable<Control, SupportTooltip>();
    private void SetSupportTooltip(Control control, string reason)
    {
        var original = _supportTooltips.GetValue(control, c => new SupportTooltip { Text = c.TooltipText });
        control.TooltipText = string.IsNullOrEmpty(reason) ? original.Text : reason;
    }
    private RenderPipeline _pipeline;
    private int _version;
    private void Refresh()
    {
        int type = (int)(Type & 0xffff);
        if (type == 2430)
        {
            Type[] types = { typeof(float), typeof(int), typeof(bool), typeof(Float3), typeof(Color), typeof(void) };
            int selected = System.Math.Min(System.Math.Max((int)Values[0], 0), types.Length - 1);
            var socketType = new ScriptType(types[selected]);
            GetBox(1).CurrentType = socketType;
            GetBox(64).CurrentType = socketType;
        }
        foreach (var socket in GetBoxes())
        {
            // Hidden closure weight sockets are internal Blender implementation details.
            socket.Visible = socket.Text != "Weight" && socket.Text != "LightIndex";
            if (type == 2417 || type == 2419)
                if (socket.Text == "IOR" || socket.Text == "Backscatter" || socket.Text == "Alpha" ||
                    socket.Text == "Diameter")
                    socket.Visible = false;
            if (type == 2405)
            {
                int method = (int)Values[1];
                if (socket.ID == 0)
                    socket.Visible = method == 2;
                if (socket.ID == 1 || socket.ID == 2 || socket.ID == 3)
                    socket.Visible = method == 1;
                if (socket.ID == 4)
                    socket.Visible = method == 0;
            }
            if (type == 2406)
            {
                int method = (int)Values[1];
                if (socket.ID == 1)
                    socket.Visible = method == 1;
                if (socket.ID == 2 || socket.ID == 3)
                    socket.Visible = method == 0;
            }
            if (type == 2422 && socket.ID == 4)
                socket.Visible = (int)Values[0] == 0;
            if (type == 2422 && socket.ID == 5)
                socket.Visible = (int)Values[0] == 1;
            var pipeline = Renderer.GetPipeline();
            string reason = pipeline != null ? pipeline.GetMaterialInputSupportReason(type, 1, socket.ID)
                                             : RenderPipeline.GetDefaultMaterialInputSupportReason(type, 1, socket.ID);
            socket.Enabled = Surface.CanEdit && string.IsNullOrEmpty(reason);
            SetSupportTooltip(socket, reason);
            if (socket is InputBox input && input.DefaultValueEditor != null)
            {
                input.DefaultValueEditor.Visible = socket.Visible && !socket.HasAnyConnection;
                input.DefaultValueEditor.Enabled = socket.Enabled;
            }
        }
        var active = Renderer.GetPipeline();
        string support = active != null ? active.GetMaterialInputSupportReason(type, 0)
                                        : RenderPipeline.GetDefaultMaterialInputSupportReason(type, 0);
        TooltipText = string.IsNullOrEmpty(support) ? Archetype.Description : support;
        foreach (var element in Elements)
        {
            if (element is Box || !(element is Control control)) continue;
            string reason = active != null ? active.GetMaterialInputSupportReason(type, 2, element.Archetype.ValueIndex)
                                           : RenderPipeline.GetDefaultMaterialInputSupportReason(type, 2, element.Archetype.ValueIndex);
            control.Enabled = Surface.CanEdit && string.IsNullOrEmpty(reason);
            SetSupportTooltip(control, reason);
        }
        Archetype.ContentLayout?.Arrange(this);
    }
}
}
