// Copyright (c) Wojciech Figat. All rights reserved.
using System;
using FlaxEditor.CustomEditors;
using FlaxEditor.GUI.Dialogs;
using FlaxEditor.Scripting;
using FlaxEngine;
using FlaxEngine.GUI;

namespace FlaxEditor.Surface.Archetypes
{
    internal static class ShaderBufferNodes
    {
        internal const string DefaultLayout = "{\"Name\":\"BufferData\",\"Stride\":16,\"Fields\":[{\"Name\":\"Value\",\"Type\":3,\"Offset\":0}]}";
        internal static GPUBufferLayout Parse(string json) => FlaxEngine.Json.JsonSerializer.Deserialize<GPUBufferLayout>(json);
        internal static string Serialize(GPUBufferLayout layout)
        {
            // Persist explicit enum numbers, so both native and managed graph readers use the same field encoding.
            var fields = new System.Collections.Generic.List<object>();
            foreach (var field in layout.Fields ?? Array.Empty<GPUBufferLayoutField>())
                fields.Add(new { field.Name, Type = (int)field.Type, field.Offset });
            return Newtonsoft.Json.JsonConvert.SerializeObject(new { layout.Name, layout.Stride, Fields = fields });
        }
        private sealed class LayoutDialog : Dialog
        {
            private readonly CustomEditorPresenter _presenter;
            private readonly Action<GPUBufferLayout> _apply;
            private readonly Label _error;
            public LayoutDialog(GPUBufferLayout layout, Action<GPUBufferLayout> apply) : base("Shader Buffer Layout")
            {
                _dialogSize = Size = new Float2(540,440); _apply = apply;
                var panel = new Panel { Parent = this, Bounds = new Rectangle(8,8,524,348), ScrollBars = ScrollBars.Vertical };
                _presenter = new CustomEditorPresenter(null); _presenter.Panel.Parent = panel; _presenter.Select(layout);
                _error = new Label(8,360,524,36) { Parent = this, TextColor = Color.OrangeRed, Wrapping = TextWrapping.WrapWords };
                var applyButton = new Button(348,404,88,24) { Text = "Apply", Parent = this };
                applyButton.Clicked += () =>
                {
                    var result = (GPUBufferLayout)_presenter.Selection[0];
                    _error.Text = result.GetValidationError();
                    if (!string.IsNullOrEmpty(_error.Text)) return;
                    _apply(result); Close(DialogResult.OK);
                };
                var cancel = new Button(444,404,88,24) { Text = "Cancel", Parent = this };
                cancel.Clicked += () => Close(DialogResult.Cancel);
            }
        }
        private sealed class LayoutNode : SurfaceNode
        {
            public LayoutNode(uint id, VisjectSurfaceContext context, NodeArchetype arch, GroupArchetype group) : base(id,context,arch,group) { }
            public override void OnSurfaceLoaded(SurfaceNodeActions action)
            {
                base.OnSurfaceLoaded(action);
                var edit = new Button(10,48,220,22) { Text = "Edit layout", Parent = this };
                edit.Clicked += () => new LayoutDialog(Parse((string)Values[0]), value => SetValue(0,Serialize(value))).Show(this);
                UpdateLabel();
            }
            public override void OnValuesChanged() { base.OnValuesChanged(); UpdateLabel(); }
            private void UpdateLabel()
            {
                if (GetBox(0) == null) return;
                try
                {
                    var layout = Parse((string)Values[0]);
                    GetBox(0).Text = $"{layout.Name} ({layout.Stride} bytes)";
                    GetBox(0).TooltipText = layout.GetValidationError();
                }
                catch (Exception ex) { GetBox(0).TooltipText = ex.Message; }
            }
        }
        private sealed class ReadNode : SurfaceNode, IParametersDependantNode
        {
            private string _lastDefinition, _lastField;
            private SurfaceNode _definitionNode;
            private void DefinitionChanged() { _lastDefinition = null; UpdateType(); }
            public override void OnDestroy()
            {
                if (_definitionNode != null) _definitionNode.ValuesChanged -= DefinitionChanged;
                _definitionNode = null;
                base.OnDestroy();
            }
            public ReadNode(uint id, VisjectSurfaceContext context, NodeArchetype arch, GroupArchetype group) : base(id,context,arch,group) { }
            public override void OnSurfaceLoaded(SurfaceNodeActions action) { base.OnSurfaceLoaded(action); UpdateType(); }
            public override void OnValuesChanged() { base.OnValuesChanged(); _lastDefinition = null; UpdateType(); }
            public override void ConnectionTick(Elements.Box box) { base.ConnectionTick(box); UpdateType(); }
            private SurfaceParameter BufferParameter()
            {
                var buffer=GetBox(0);if(buffer==null||!buffer.HasAnyConnection)return null;
                var source=buffer.Connections[0].ParentNode;
                for(int i=0;i<32&&source.GroupArchetype.GroupID==7&&source.Archetype.TypeID==29;i++)
                {var input=source.GetBox(0);if(!input.HasAnyConnection)return null;source=input.Connections[0].ParentNode;}
                return source.GroupArchetype.GroupID==6&&source.Archetype.TypeID==1?Context.GetParameter((Guid)source.Values[0]):null;
            }
            public void OnParamCreated(SurfaceParameter p){DefinitionChanged();}
            public void OnParamRenamed(SurfaceParameter p){DefinitionChanged();}
            public void OnParamEdited(SurfaceParameter p){DefinitionChanged();}
            public void OnParamDeleted(SurfaceParameter p){DefinitionChanged();}
            public bool IsParamUsed(SurfaceParameter p)=>BufferParameter()==p&&GetBox(3).HasAnyConnection;
            private void UpdateType()
            {
                var input = GetBox(1); var output = GetBox(3); if (input == null || output == null) return;
                string definition = BufferParameter()?.BufferLayoutJson;
                input.Visible=input.HasAnyConnection && string.IsNullOrEmpty(definition);
                SurfaceNode definitionNode = null;
                if (string.IsNullOrEmpty(definition) && input.HasAnyConnection)
                {
                    var source = input.Connections[0].ParentNode;
                    for (int i=0;i<32 && source.Archetype.TypeID==29 && source.GroupArchetype.GroupID==7;i++)
                    {
                        var route = source.GetBox(0); if (!route.HasAnyConnection) break;
                        source = route.Connections[0].ParentNode;
                    }
                    if (source.Archetype.TypeID==40 && source.GroupArchetype.GroupID==7) { definition = source.Values[0] as string; definitionNode = source; }
                }
                if (_definitionNode != definitionNode)
                {
                    if (_definitionNode != null) _definitionNode.ValuesChanged -= DefinitionChanged;
                    _definitionNode = definitionNode;
                    if (_definitionNode != null) _definitionNode.ValuesChanged += DefinitionChanged;
                }
                string name = Values[0] as string;
                if (definition == _lastDefinition && name == _lastField) return;
                _lastDefinition = definition; _lastField = name;
                var types = new[] { typeof(float),typeof(Float2),typeof(Float3),typeof(Float4),typeof(int),typeof(Int2),typeof(Int3),typeof(Int4),typeof(uint),typeof(bool) };
                output.CurrentType = new ScriptType(typeof(float));
                output.Text = "Value";
                try
                {
                    if (definition == null) return;
                    var layout = Parse(definition);
                    foreach (var field in layout.Fields ?? Array.Empty<GPUBufferLayoutField>())
                        if (field.Name == name && (uint)field.Type < types.Length)
                        {
                            output.CurrentType = new ScriptType(types[(int)field.Type]); output.Text = field.Name;
                            output.TooltipText = $"{layout.Name}.{field.Name}, byte offset {field.Offset}, stride {layout.Stride}"; return;
                        }
                    output.TooltipText = "Field is not defined in the connected layout.";
                }
                catch (Exception ex) { output.TooltipText = ex.Message; }
            }
        }
        internal static NodeArchetype Layout() => new NodeArchetype
        {
            TypeID = 40, Title = "Buffer Layout (Legacy)", Description = "Defines a named buffer record with typed fields, byte offsets and stride. Shared by every connected field read.",
            Flags = NodeFlags.MaterialGraph | NodeFlags.NoSpawnViaGUI, Size = new Float2(240,85), DefaultValues = new object[] { DefaultLayout },
            Create = (id,context,arch,group) => new LayoutNode(id,context,arch,group),
            Elements = new[] { NodeElementArchetype.Factory.Output(0,"Layout",typeof(GPUBufferLayout),0) },
        };
        internal static NodeArchetype Read() => new NodeArchetype
        {
            TypeID = 41, Title = "Read Buffer Field", Description = "Reads a named field from a GPUBuffer parameter using the record type declared on the parameter. Bind a raw shader-resource buffer. Invalid indices or incomplete records return zero.",
            Flags = NodeFlags.MaterialGraph, Size = new Float2(240,125), DefaultValues = new object[] { "Value",0 },
            Create = (id,context,arch,group) => new ReadNode(id,context,arch,group),
            Elements = new[]
            {
                NodeElementArchetype.Factory.TextBox(0,0,210,18,0,false),
                NodeElementArchetype.Factory.Input(2,"Buffer",true,typeof(GPUBuffer),0),
                NodeElementArchetype.Factory.Input(3,"Layout",true,typeof(GPUBufferLayout),1),
                NodeElementArchetype.Factory.Input(4,"Index",true,typeof(int),2,1),
                NodeElementArchetype.Factory.Output(2,"Value",typeof(float),3),
            },
        };
    }
}
