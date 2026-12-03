// Copyright (c) Wojciech Figat. All rights reserved.
using System;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.CompilerServices;
using FlaxEditor.CustomEditors;
using FlaxEditor.GUI.Dialogs;
using FlaxEditor.Scripting;
using FlaxEditor.Surface.Elements;
using FlaxEditor.Surface.Undo;
using FlaxEngine;
using FlaxEngine.GUI;
using JsonSerializer = FlaxEngine.Json.JsonSerializer;
using LayoutConstants = FlaxEditor.Surface.Constants;

namespace FlaxEditor.Surface.Archetypes
{
    /// <summary>Interface and serialized socket layout; renderer evaluation is separate.</summary>
    internal sealed class BlenderInputNode : SurfaceNode
    {
        internal enum AttributeType { Float, Integer, Boolean, Vector, Color }

        [Serializable]
        internal sealed class RayAttribute
        {
            [HideInEditor] public int Slot = -1;
            [HideInEditor] public int Generation;
            public string Name = "Attribute";
            public AttributeType Type;
        }

        [Serializable]
        private sealed class AttributeList
        {
            public RayAttribute[] Attributes = new RayAttribute[0];
        }

        private Button _attributesButton;
        private sealed class SupportTooltip { public string Text; }
        private readonly ConditionalWeakTable<Control, SupportTooltip> _supportTooltips = new ConditionalWeakTable<Control, SupportTooltip>();
        private void SetSupportTooltip(Control control, string reason)
        {
            var original = _supportTooltips.GetValue(control, c => new SupportTooltip { Text = c.TooltipText });
            control.TooltipText = string.IsNullOrEmpty(reason) ? original.Text : reason;
        }
        private string _supportReason;
        private RenderPipeline _supportPipeline;
        private int _supportHash;
        protected override Color ArchetypeColor => string.IsNullOrEmpty(_supportReason) ? base.ArchetypeColor : new Color(.3f,.3f,.3f,1);
        private bool _updating;
        private readonly Dictionary<int, int> _attributeGenerations = new Dictionary<int, int>();

        internal BlenderInputNode(uint id, VisjectSurfaceContext context, NodeArchetype arch, GroupArchetype group)
            : base(id, context, arch, group)
        {
        }

        public override void OnLoading(SurfaceNodeActions action)
        {
            // Earlier canonical nodes reserved these values as integers. Keep
            // their saved IDs/connections while introducing typed controls.
            int kind = (int)(Type & 0xffff);
            if (kind == 2004 && !(Values[0] is string)) Values[0] = string.Empty;
            if (kind == 2015)
            {
                if (!(Values[0] is Guid)) Values[0] = Guid.Empty;
                if (!(Values[1] is bool)) Values[1] = false;
            }
            if (kind == 2017)
            {
                if (!(Values[0] is bool)) Values[0] = false;
                if (!(Values[1] is string)) Values[1] = string.Empty;
            }
            base.OnLoading(action);
        }

        public override void OnLoaded(SurfaceNodeActions action)
        {
            base.OnLoaded(action);
            UpdateLayout(); // Dynamic sockets must exist before serialized connections are restored.
        }

        public override void OnSurfaceLoaded(SurfaceNodeActions action)
        {
            base.OnSurfaceLoaded(action);
            if ((Type & 0xffff) == 2108 && _attributesButton == null)
            {
                _attributesButton = new Button(8, 24 + LayoutConstants.NodeHeaderHeight, 278, 22) { Text = "Attributesâ€¦", Parent = this };
                _attributesButton.Clicked += EditAttributes;
            }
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

        public override void SetValue(int index, object value, bool graphEdited = true)
        {
            if ((Type & 0xffff) == 2108 && index == 1)
            {
                var values = (object[])Values.Clone();
                values[index] = value;
                SetValues(values, graphEdited);
                return;
            }
            base.SetValue(index, value, graphEdited);
        }

        public override void SetValues(object[] values, bool graphEdited = true)
        {
            if ((Type & 0xffff) != 2108 || values == null || values.Length != Values.Length || Equals(values[1], Values[1]))
            {
                base.SetValues(values, graphEdited);
                return;
            }
            if (_isDuringValuesEditing || !Surface.CanEdit)
                return;
            // Socket removal needs its wires in the same undo action as the values.
            var edit = new AttributeEdit(this);
            SetIsDuringValuesEditing(true);
            try
            {
                Array.Copy(values, Values, values.Length);
                OnValuesChanged();
                Surface.MarkAsEdited(graphEdited);
            }
            finally { SetIsDuringValuesEditing(false); }
            edit.End(this);
            Surface.AddBatchedUndoAction(edit);
        }

        private sealed class AttributeEdit : IUndoAction
        {
            private VisjectSurface _surface;
            private readonly ContextHandle _context;
            private readonly uint _node;
            private readonly object[] _before;
            private object[] _after;
            private readonly (int Box, BoxHandle Other)[] _beforeWires;
            private (int Box, BoxHandle Other)[] _afterWires;
            internal AttributeEdit(BlenderInputNode node)
            {
                _surface = node.Surface; _context = new ContextHandle(node.Context); _node = node.ID;
                _before = (object[])node.Values.Clone(); _beforeWires = Capture(node);
            }
            private static (int, BoxHandle)[] Capture(SurfaceNode node) => node.GetBoxes()
                .SelectMany(b => b.Connections.Select(other => (b.ID, new BoxHandle(other)))).ToArray();
            internal void End(BlenderInputNode node) { _after = (object[])node.Values.Clone(); _afterWires = Capture(node); }
            public string ActionString => "Edit raycast attributes";
            public void Do() => Apply(_after, _afterWires);
            public void Undo() => Apply(_before, _beforeWires);
            private void Apply(object[] values, (int Box, BoxHandle Other)[] wires)
            {
                var context = _context.Get(_surface);
                var node = (BlenderInputNode)context.FindNode(_node);
                node.SetIsDuringValuesEditing(true);
                try
                {
                    node.RemoveConnections();
                    Array.Copy(values, node.Values, values.Length);
                    node.OnValuesChanged();
                    foreach (var wire in wires)
                    {
                        var box = node.GetBox(wire.Box);
                        var other = wire.Other.Get(context);
                        if (!box.Connections.Contains(other)) box.Connections.Add(other);
                        if (!other.Connections.Contains(box)) other.Connections.Add(box);
                        other.OnConnectionsChanged();
                    }
                    foreach (var box in node.GetBoxes()) box.OnConnectionsChanged();
                    context.MarkAsModified();
                }
                finally { node.SetIsDuringValuesEditing(false); }
            }
            public void Dispose() { _surface = null; }
        }

        private RayAttribute[] ReadAttributes()
        {
            try
            {
                return JsonSerializer.Deserialize<AttributeList>((string)Values[1])?.Attributes ?? new RayAttribute[0];
            }
            catch
            {
                return new RayAttribute[0];
            }
        }

        private static Type AttributeSocketType(AttributeType type)
        {
            switch (type)
            {
            case AttributeType.Integer: return typeof(int);
            case AttributeType.Boolean: return typeof(bool);
            case AttributeType.Vector: return typeof(Float3);
            case AttributeType.Color: return typeof(Color);
            default: return typeof(float);
            }
        }

        private void UpdateLayout()
        {
            if (_updating || Values == null || Values.Length < 6)
                return;
            _updating = true;
            try
            {
                int kind = (int)(Type & 0xffff);
                bool constant = kind == 2013 || kind == 2018 || kind == 2100 || kind == 2101 || kind == 2104;
                foreach (var box in GetBoxes())
                {
                    bool visible = !constant || box.IsOutput;
                    if (kind == 2106 && box.ID == 2)
                        visible = (int)Values[0] == 1;
                    box.Visible = visible;
                    if (box is InputBox input && input.DefaultValueEditor != null)
                        input.DefaultValueEditor.Visible = visible && !input.HasAnyConnection;
                }
                if (kind == 2014)
                {
                    bool radial = (int)Values[0] == 0;
                    foreach (var element in Elements)
                    {
                        if (!(element is Control control) || element is Box)
                            continue;
                        if (element.Archetype.ValueIndex == 1)
                            control.Visible = radial;
                        if (element.Archetype.ValueIndex == 2)
                            control.Visible = !radial;
                    }
                }
                if (kind == 2108)
                    UpdateAttributes();
                ApplyPipelineSupport();
                Archetype.ContentLayout?.Arrange(this);
            }
            finally
            {
                _updating = false;
            }
        }

        private string SupportReason(int kind, int elementKind, int index = -1)
        {
            var pipeline = Renderer.GetPipeline();
            return pipeline != null ? pipeline.GetMaterialInputSupportReason(kind, elementKind, index) :
                RenderPipeline.GetDefaultMaterialInputSupportReason(kind, elementKind, index);
        }

        private void ApplyPipelineSupport()
        {
            int kind = (int)(Type & 0xffff);
            _supportReason = SupportReason(kind, 0);
            foreach (var box in GetBoxes())
            {
                string reason = SupportReason(kind, 1, box.ID);
                box.Enabled = string.IsNullOrEmpty(reason) && Surface.CanEdit;
                SetSupportTooltip(box, reason);
                if (box is InputBox input && input.DefaultValueEditor != null)
                {
                    string propertyReason = input.Archetype.ValueIndex >= 0 ? SupportReason(kind, 2, input.Archetype.ValueIndex) : null;
                    input.DefaultValueEditor.Enabled = box.Enabled && string.IsNullOrEmpty(propertyReason);
                    SetSupportTooltip(input.DefaultValueEditor, string.IsNullOrEmpty(reason) ? propertyReason : reason);
                }
            }
            foreach (var element in Elements)
            {
                if (element is Box || !(element is Control control)) continue;
                string reason = SupportReason(kind, 2, element.Archetype.ValueIndex);
                control.Enabled = string.IsNullOrEmpty(reason) && Surface.CanEdit;
                SetSupportTooltip(control, reason);
            }
            if (_attributesButton != null) _attributesButton.Enabled = string.IsNullOrEmpty(_supportReason) && Surface.CanEdit;
            TooltipText = string.IsNullOrEmpty(_supportReason) ? Archetype.Description : _supportReason;
        }

        public override void OnSurfaceCanEditChanged(bool canEdit)
        {
            base.OnSurfaceCanEditChanged(canEdit);
            ApplyPipelineSupport();
        }

        public override void Update(float deltaTime)
        {
            base.Update(deltaTime);
            var pipeline = Renderer.GetPipeline();
            int hash = pipeline != null ? unchecked((int)pipeline.GetMaterialInputSupportVersion()) : 0;
            if (pipeline != _supportPipeline || hash != _supportHash)
            {
                _supportPipeline = pipeline;
                _supportHash = hash;
                ApplyPipelineSupport();
            }
        }


        private void UpdateAttributes()
        {
            var keep = new HashSet<int>();
            int row = 10;
            foreach (var attribute in ReadAttributes())
            {
                if (attribute == null || attribute.Slot < 0 || attribute.Slot >= 23)
                    continue;
                int input = 16 + attribute.Slot, output = 160 + attribute.Slot * 2;
                // Reusing a removed slot must not attach the old attribute's wires.
                if (_attributeGenerations.TryGetValue(attribute.Slot, out int generation) && generation != attribute.Generation)
                {
                    RemoveElement(GetBox(input));
                    RemoveElement(GetBox(output));
                    RemoveElement(GetBox(output + 1));
                }
                _attributeGenerations[attribute.Slot] = attribute.Generation;
                keep.Add(input);
                keep.Add(output);
                AddBox(false, input, row, attribute.Name, new ScriptType(typeof(string)), true, 9 + attribute.Slot);
                AddBox(true, output, row++, attribute.Name, new ScriptType(AttributeSocketType(attribute.Type)), false);
                if (attribute.Type == AttributeType.Color)
                {
                    keep.Add(output + 1);
                    AddBox(true, output + 1, row++, attribute.Name + " Alpha", new ScriptType(typeof(float)), false);
                }
            }
            foreach (var box in GetBoxes().Where(b => b.ID >= 16 && b.ID < 64 || b.ID >= 160).ToArray())
            {
                if (!keep.Contains(box.ID))
                    RemoveElement(box);
            }
            foreach (int slot in _attributeGenerations.Keys.Where(s => !keep.Contains(16 + s)).ToArray())
                _attributeGenerations.Remove(slot);
            Resize(294, System.Math.Max(10, row + 1) * LayoutConstants.LayoutOffsetY);
        }

        private void EditAttributes()
        {
            var data = new AttributeList { Attributes = ReadAttributes() };
            new AttributesDialog(data, edited =>
            {
                var attributes = edited.Attributes ?? new RayAttribute[0];
                // GRAPH_NODE_MAX_VALUES=32. Nine fixed values leave 23 named attribute slots.
                if (attributes.Length > 23)
                    return "This graph format supports up to 23 sampled attributes per Raycast node.";
                var used = new HashSet<int>();
                foreach (var a in attributes)
                {
                    if (a == null || a.Slot < 0 || a.Slot >= 23 || !used.Add(a.Slot))
                    {
                        if (a != null) a.Slot = -1;
                    }
                }
                var values = (object[])Values.Clone();
                int nextGeneration = System.Math.Max((int)Values[2], ReadAttributes().Select(a => a.Generation).DefaultIfEmpty().Max());
                foreach (var a in attributes)
                {
                    if (a == null) continue;
                    if (a.Slot < 0)
                    {
                        a.Slot = Enumerable.Range(0, 23).First(i => !used.Contains(i));
                        used.Add(a.Slot);
                        a.Generation = ++nextGeneration;
                    }
                    values[9 + a.Slot] = a.Name ?? string.Empty;
                }
                values[1] = JsonSerializer.Serialize(edited);
                values[2] = nextGeneration;
                SetValues(values);
                return null;
            }).Show(this);
        }

        private sealed class AttributesDialog : Dialog
        {
            private readonly CustomEditorPresenter _presenter;

            internal AttributesDialog(AttributeList data, Func<AttributeList, string> apply) : base("Raycast Attributes")
            {
                _dialogSize = Size = new Float2(620, 560);
                var panel = new Panel { Parent = this, Bounds = new Rectangle(8, 8, 604, 470), ScrollBars = ScrollBars.Vertical };
                _presenter = new CustomEditorPresenter(null);
                _presenter.Panel.Parent = panel;
                _presenter.Select(data);
                var error = new Label(8, 482, 604, 34) { Parent = this };
                new Button(420, 524, 88, 24) { Text = "Apply", Parent = this }.Clicked += () =>
                {
                    var reason = apply((AttributeList)_presenter.Selection[0]);
                    if (reason == null) Close(DialogResult.OK);
                    else error.Text = reason;
                };
                new Button(516, 524, 88, 24) { Text = "Cancel", Parent = this }.Clicked += () => Close(DialogResult.Cancel);
            }
        }
    }
}
