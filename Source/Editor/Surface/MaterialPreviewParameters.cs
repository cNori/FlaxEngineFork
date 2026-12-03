// Copyright (c) Wojciech Figat. All rights reserved.

using System;
using System.Collections.Generic;
using System.Linq;
using FlaxEditor.Scripting;
using FlaxEditor.Surface.Elements;
using FlaxEngine;

namespace FlaxEditor.Surface
{
    /// <summary>
    /// Compiles editable socket defaults as uniforms in a separate preview graph.
    /// The authoring graph and the saved material retain their literal values.
    /// </summary>
    [HideInEditor]
    internal sealed class MaterialPreviewParameters
    {
        private sealed class Owner : IVisjectSurfaceOwner
        {
            public Asset SurfaceAsset => null;
            public string SurfaceName => "Material preview parameters";
            public byte[] SurfaceData { get; set; }
            public VisjectSurfaceContext ParentContext => null;
            public FlaxEditor.Undo Undo => null;
            public void OnContextCreated(VisjectSurfaceContext context) { }
            public void OnSurfaceEditedChanged() { }
            public void OnSurfaceGraphEdited() { }
            public void OnSurfaceClose() { }
        }

        private sealed class SourceNode
        {
            internal uint Type;
            internal object[] Values;
            internal readonly Dictionary<int, (Type Type, (uint Node, int Box)[] Links)> Ports = new Dictionary<int, (Type, (uint, int)[])>();
            internal readonly HashSet<int> UniformValues = new HashSet<int>();
        }
        private readonly Dictionary<uint, SourceNode> _sourceNodes = new Dictionary<uint, SourceNode>();
        private readonly Dictionary<Guid, (ScriptType Type, string Name, bool Public, string Layout)> _sourceParameters = new Dictionary<Guid, (ScriptType, string, bool, string)>();
        private readonly Dictionary<(uint Node, int Input), Guid> _ids = new Dictionary<(uint, int), Guid>();
        internal readonly Dictionary<Guid, object> Values = new Dictionary<Guid, object>();

        private static bool IsUniformValue(object value)
        {
            return value is float || value is int || value is bool || value is Float2 || value is Float3 || value is Float4 || value is Color;
        }

        private static bool IsConstantNode(SurfaceNode node)
        {
            var type=node.Type & 0xffff;
            return node.Type >> 16 == 2 && type >= 1 && type <= 7 && node.Values?.Length > 0 && IsUniformValue(node.Values[0]);
        }

        internal byte[] Build(byte[] source) => Build(source, 0, 0);

        internal byte[] Build(byte[] source, uint previewNode, int outputBox)
        {
            var owner = new Owner { SurfaceData = source };
            var graph = new MaterialSurface(owner);
            try
            {
                if (graph.Load())
                    throw new InvalidOperationException("Cannot load the material preview graph.");
                _sourceNodes.Clear();
                foreach (var node in graph.Nodes)
                {
                    var snapshot = new SourceNode { Type = node.Type, Values = node.Values == null ? Array.Empty<object>() : (object[])node.Values.Clone() };
                    for (int i=0;i<snapshot.Values.Length;i++) if (snapshot.Values[i] is byte[] bytes) snapshot.Values[i]=(byte[])bytes.Clone();
                    foreach (var port in node.GetBoxes())
                    {
                        snapshot.Ports.Add(port.ID, (port.CurrentType.Type, port.Connections.Select(x => (x.ParentNode.ID, x.ID)).ToArray()));
                        if (port is InputBox input && !input.HasAnyConnection && input.HasValue && !input.HasCustomValueAccess && input.Archetype.ValueIndex >= 0 && IsUniformValue(input.Value))
                            snapshot.UniformValues.Add(input.Archetype.ValueIndex);
                    }
                    if (IsConstantNode(node)) snapshot.UniformValues.Add(0);
                    _sourceNodes.Add(node.ID, snapshot);
                }
                _sourceParameters.Clear();
                foreach (var parameter in graph.Parameters)
                    _sourceParameters.Add(parameter.ID,(parameter.Type,parameter.Name,parameter.IsPublic,parameter.BufferLayoutJson));
                if (previewNode != 0)
                {
                    var node = graph.Context.FindNode(previewNode);
                    var output = node?.GetBox(outputBox);
                    if (output == null)
                        throw new InvalidOperationException("The preview output no longer exists.");
                    var root = graph.FindNode(1, 55) ?? graph.FindNode(1, 1);
                    if (root != null)
                    {
                        foreach (var socket in root.GetBoxes()) socket.RemoveConnections();
                        graph.Nodes.Remove(root);
                        root.Dispose();
                    }
                    root = graph.Context.SpawnNode(1, 55, Float2.Zero);
                    if (output.CurrentType.Type == typeof(void))
                        output.Connect(root.GetBox(node.Type == ((1u << 16) | 64u) ? 15 : 0));
                    else
                    {
                        var unlit = graph.Context.SpawnNode(1, 65, Float2.Zero);
                        output.Connect(unlit.GetBox(1));
                        unlit.GetBox(0).Connect(root.GetBox(0));
                    }
                }
                var values = new Dictionary<Guid, object>();
                foreach (var parameter in graph.Parameters) values[parameter.ID]=parameter.Value;
                // Snapshot the authoring nodes before inserting parameter getters.
                foreach (var node in graph.Nodes.ToArray())
                {
                    if (IsConstantNode(node))
                    {
                        var key=(node.ID,-1);
                        if (!_ids.TryGetValue(key,out var id)) _ids.Add(key,id=Guid.NewGuid());
                        var value=node.Values[0];var type=value.GetType();var neutral=Activator.CreateInstance(type);
                        values.Add(id,value);
                        graph.Parameters.Add(new SurfaceParameter { ID=id,Name=$"__PreviewConstant_{node.ID}",Type=new ScriptType(type),IsPublic=true,Value=neutral });
                        var getter=graph.Context.SpawnNode(6,1,Float2.Zero,new object[]{id});
                        foreach (var output in node.GetBoxes().OfType<OutputBox>())
                            foreach (var destination in output.Connections.ToArray()) getter.GetBox(output.ID).Connect(destination);
                        node.Values[0]=neutral;
                    }
                    foreach (var box in node.GetBoxes().OfType<InputBox>())
                    {
                        if (box.HasAnyConnection || !box.HasValue || box.HasCustomValueAccess || box.Archetype.ValueIndex < 0)
                            continue;
                        var value = box.Value;
                        if (!IsUniformValue(value))
                            continue;
                        var key = (node.ID, box.ID);
                        if (!_ids.TryGetValue(key, out var id))
                            _ids.Add(key, id = Guid.NewGuid());
                        values.Add(id, value);
                        var type = value.GetType();
                        var neutral = Activator.CreateInstance(type);
                        var parameter = new SurfaceParameter
                        {
                            ID = id,
                            Name = $"__PreviewInput_{node.ID}_{box.ID}",
                            Type = new ScriptType(type),
                            IsPublic = true,
                            Value = neutral,
                        };
                        graph.Parameters.Add(parameter);
                        var getter = graph.Context.SpawnNode(6, 1, Float2.Zero, new object[] { id });
                        if (getter == null || getter.GetBox(0) == null)
                            throw new InvalidOperationException("Cannot create a material preview parameter.");
                        getter.GetBox(0).Connect(box);
                        // Both the unused socket default and parameter default are
                        // canonical: dragging a value must not change shader source.
                        node.Values[box.Archetype.ValueIndex] = neutral;
                    }
                }
                if (graph.Save())
                    throw new InvalidOperationException("Cannot serialize the material preview graph.");
                Values.Clear();
                foreach (var value in values)
                    Values.Add(value.Key, value.Value);
                return owner.SurfaceData;
            }
            finally
            {
                graph.Dispose();
            }
        }

        // The common slider path compares existing controls and updates uniforms.
        // It never reconstructs a second UI graph or queues a shader compilation.
        internal bool TryUpdateValues(MaterialSurface graph)
        {
            if (graph.Nodes.Count != _sourceNodes.Count || graph.Parameters.Count != _sourceParameters.Count) return false;
            var next = new Dictionary<Guid, object>(Values);
            foreach (var parameter in graph.Parameters)
            {
                if (!_sourceParameters.TryGetValue(parameter.ID,out var source) || source.Type != parameter.Type || source.Name != parameter.Name || source.Public != parameter.IsPublic || source.Layout != parameter.BufferLayoutJson) return false;
                next[parameter.ID]=parameter.Value;
            }
            foreach (var node in graph.Nodes)
            {
                if (!_sourceNodes.TryGetValue(node.ID,out var source) || source.Type != node.Type || source.Values.Length != (node.Values?.Length ?? 0)) return false;
                for (int i=0;i<(node.Values?.Length ?? 0);i++)
                {
                    if (source.UniformValues.Contains(i))
                    {
                        if (!IsUniformValue(node.Values[i]) || source.Values[i]?.GetType() != node.Values[i]?.GetType()) return false;
                    }
                    else if (!FlaxEngine.Json.JsonSerializer.ValueEquals(source.Values[i],node.Values[i])) return false;
                }
                if (IsConstantNode(node) && _ids.TryGetValue((node.ID,-1),out var constant)) next[constant]=node.Values[0];
                var ports=node.GetBoxes();if (ports.Count != source.Ports.Count) return false;
                foreach (var port in ports)
                {
                    if (!source.Ports.TryGetValue(port.ID,out var before) || before.Type != port.CurrentType.Type || before.Links.Length != port.Connections.Count) return false;
                    foreach (var link in port.Connections) if (!before.Links.Contains((link.ParentNode.ID,link.ID))) return false;
                    if (port is InputBox input && source.UniformValues.Contains(input.Archetype.ValueIndex) && _ids.TryGetValue((node.ID,port.ID),out var id)) next[id]=input.Value;
                }
            }
            Values.Clear();foreach (var value in next) Values.Add(value.Key,value.Value);
            return true;
        }

        internal void Apply(Material material)
        {
            if (!material || !material.IsLoaded)
                return;
            foreach (var parameter in material.Parameters)
                if (Values.TryGetValue(parameter.ParameterID, out var value))
                    parameter.Value = value;
        }
    }
}
