// Copyright (c) Wojciech Figat. All rights reserved.

using System;
using System.Collections.Generic;
using System.Linq;
using RoutingTools = FlaxEditor.Surface.Archetypes.Tools;
using FlaxEditor.GUI.Input;
using FlaxEditor.Surface.ContextMenu;
using FlaxEditor.Scripting;
using FlaxEditor.Surface;
using FlaxEditor.Surface.Elements;
using FlaxEngine;
using FlaxEngine.GUI;
using FlaxEngine.Utilities;

namespace FlaxEditor.Windows
{
    internal sealed class RenderPipelineGraphWindow : EditorWindow, IVisjectSurfaceOwner
    {
        private const uint ParametersId = 0x7fffffff;
        private const uint EditorWorldId = 0;
        private const uint WorldId = 1;
        private const uint OutputId = 2;
        private const NodeFlags EndpointFlags = NodeFlags.AllGraphs | NodeFlags.NoRemove | NodeFlags.NoSpawnViaGUI | NodeFlags.NoCloseButton;

        private static readonly NodeArchetype WorldNode = new NodeArchetype
        {
            TypeID = 1,
            Title = "World",
            Flags = EndpointFlags,
            Size = new Float2(245, 80),
        };

        private static readonly NodeArchetype EditorWorldNode = new NodeArchetype
        {
            TypeID = 3,
            Title = "EditorWorld",
            Flags = EndpointFlags,
            Size = new Float2(245, 80),
        };

        private static readonly NodeArchetype ParametersNode = new NodeArchetype
        {
            TypeID = 4,
            Title = "Compositor Parameters",
            Flags = EndpointFlags,
            Size = new Float2(300, 80),
        };

        private static readonly NodeArchetype OutputNode = new NodeArchetype
        {
            TypeID = 2,
            Title = "Output",
            Flags = EndpointFlags,
            Size = new Float2(180, 80),
        };

        private static readonly GroupArchetype Group = new GroupArchetype
        {
            GroupID = 1,
            Name = "Render Pipeline",
            Color = new Color(72, 115, 170),
            Archetypes = new[] { WorldNode, EditorWorldNode, ParametersNode, OutputNode },
        };

        private static readonly GroupArchetype RoutingGroup = new GroupArchetype
        {
            GroupID = 7,
            Name = "Routing",
            Color = Group.Color,
            Archetypes = new[] { new NodeArchetype
            {
                TypeID = 29, Title = "Reroute", Description = "Route a wire without adding a rendering stage.",
                Create = (id, context, arch, group) => new RoutingTools.RerouteNode(id, context, arch, group),
                Flags = NodeFlags.AllGraphs | NodeFlags.NoCloseButton | NodeFlags.FixedSize,
                Size = RoutingTools.RerouteNode.DefaultSize,
                ConnectionsHints = ConnectionsHint.All,
                IndependentBoxes = new[] { 0 }, DependentBoxes = new[] { 1 },
                Elements = new[] {
                    NodeElementArchetype.Factory.Input(0, string.Empty, true, null, 0),
                    NodeElementArchetype.Factory.Output(0, string.Empty, null, 1, true),
                },
            } },
        };

        private readonly VisjectSurface _surface;
        private readonly GroupArchetype _stageGroup;
        private readonly InputBox _output;
        private readonly Dictionary<Box, RenderStageResource> _ports = new Dictionary<Box, RenderStageResource>();
        private readonly Dictionary<uint, SurfaceNode> _nodes = new Dictionary<uint, SurfaceNode>();
        private readonly Dictionary<uint, FlaxEngine.GUI.TextBox> _filterTypes = new Dictionary<uint, FlaxEngine.GUI.TextBox>();
        private readonly Dictionary<uint, FlaxEngine.GUI.CheckBox> _sortDirections = new Dictionary<uint, FlaxEngine.GUI.CheckBox>();
        private readonly Dictionary<uint, Func<string>> _settings = new Dictionary<uint, Func<string>>();
        private readonly List<RenderPipelineGraphStage> _stages = new List<RenderPipelineGraphStage>();
        private readonly Action<RenderPipelineCompositorGraph> _save;
        private RenderPipelineCompositorGraph _graph;
        private bool _editingConnection;
        private bool _layoutDirty;
        private float _layoutSaveDelay;
        private Float2 _observedViewPosition;
        private float _observedViewScale;

        public RenderPipelineGraphWindow(Editor editor, RenderStageResource[] worldOutputs, string compositorName,
                                         RenderPipelineCompositorGraph graph, Action<RenderPipelineCompositorGraph> save)
            : this(editor, worldOutputs, Array.Empty<RenderStageResource>(), compositorName, graph, save)
        {
        }

        public RenderPipelineGraphWindow(Editor editor, RenderStageResource[] worldOutputs, RenderStageResource[] editorOutputs,
                                         string compositorName, RenderPipelineCompositorGraph graph, Action<RenderPipelineCompositorGraph> save)
            : base(editor, false, ScrollBars.None)
        {
            Title = compositorName + " Render Graph";
            _graph = graph;
            _save = save;
            _stageGroup = CreateStageGroup();
            _surface = new PipelineSurface(this, new List<GroupArchetype> { Group, _stageGroup, RoutingGroup })
            {
                AnchorPreset = AnchorPresets.StretchAll,
                Offsets = Margin.Zero,
                Parent = this,
            };

            var world = new SurfaceNode(WorldId, _surface.Context, WorldNode, Group);
            AddPorts(world, null, worldOutputs);
            AddNode(world, graph.ViewScale > 0 ? graph.WorldPosition : new Float2(20, 20));

            var editorWorld = new SurfaceNode(EditorWorldId, _surface.Context, EditorWorldNode, Group);
            AddPorts(editorWorld, null, editorOutputs);
            AddNode(editorWorld, graph.ViewScale > 0 ? graph.EditorWorldPosition : new Float2(20, 220));

            var parameters = new SurfaceNode(ParametersId, _surface.Context, ParametersNode, Group);
            var parameterPorts = new List<RenderStageResource>();
            foreach (var parameter in graph.Parameters ?? Array.Empty<RenderPipelineCompositorParameter>())
            {
                string label = string.IsNullOrEmpty(parameter.DisplayName) ? parameter.Name : parameter.DisplayName;
                if (!string.IsNullOrEmpty(parameter.Group)) label = parameter.Group + " / " + label;
                parameterPorts.Add(new RenderStageResource
                {
                    Name = parameter.Name, DisplayName = label,
                    Type = parameter.Type == RenderPipelineParameterType.Boolean ? RenderGraphResourceType.Boolean :
                           parameter.Type == RenderPipelineParameterType.Float ? RenderGraphResourceType.Float : RenderGraphResourceType.Integer,
                    SharedResourceName = string.IsNullOrEmpty(parameter.Tooltip) ? "Parameters." + parameter.Name : parameter.Tooltip,
                });
            }
            AddPorts(parameters, null, parameterPorts.ToArray());
            AddNode(parameters, graph.ViewScale > 0 ? graph.ParametersPosition : new Float2(-320, 400));

            var output = new SurfaceNode(OutputId, _surface.Context, OutputNode, Group);
            _output = new InputBox(output, NodeElementArchetype.Factory.Input(0, "GPU Resource", true, typeof(GPUResource), 0));
            output.AddElement(_output);
            AddNode(output, graph.ViewScale > 0 ? graph.OutputPosition : new Float2(650, 20));

            foreach (var stage in graph.StageNodes ?? Array.Empty<RenderPipelineGraphStage>())
            {
                if (stage.Id > OutputId && stage.Id != ParametersId && !_nodes.ContainsKey(stage.Id) && !string.IsNullOrEmpty(stage.TypeName))
                    AddStageNode(stage);
            }

            foreach (var route in graph.RerouteNodes ?? Array.Empty<RenderPipelineGraphReroute>())
            {
                if (route.Id > OutputId && route.Id != ParametersId && !_nodes.ContainsKey(route.Id))
                    AddNode(NodeFactory.CreateNode(route.Id, _surface.Context, RoutingGroup, RoutingGroup.Archetypes.First()), route.Position);
            }

            foreach (var link in graph.Links ?? Array.Empty<RenderPipelineGraphLink>())
            {
                var source = FindPort(link.Source, link.SourcePort, true);
                var target = link.Target == OutputId ? _output : FindPort(link.Target, link.TargetPort, false);
                if (source != null && target != null && !target.HasAnyConnection && CanConnect(source, target))
                    source.CreateConnection(target);
            }

            if (!_output.HasAnyConnection && !string.IsNullOrEmpty(graph.OutputResource))
            {
                var legacy = FindPort(WorldId, graph.OutputResource, true);
                if (legacy != null && CanConnect(legacy, _output))
                    legacy.CreateConnection(_output);
            }

            _surface.NodesConnected += OnConnected;
            _surface.NodesDisconnected += OnDisconnected;
            _surface.NodeDeleted += OnDeleted;
            if (graph.ViewScale > 0)
            {
                _surface.ViewScale = graph.ViewScale;
                _surface.ViewPosition = graph.ViewPosition;
            }
            else
            {
                _surface.ShowWholeGraph();
            }
            ObserveViewport();
        }

        public override void Update(float deltaTime)
        {
            base.Update(deltaTime);
            ObserveViewport();
            if (_layoutDirty && (_layoutSaveDelay -= deltaTime) <= 0)
                SaveLayout();
        }

        internal void FlushPendingEdits()
        {
            ObserveViewport();
            if (_layoutDirty)
                SaveLayout();
        }

        protected override void OnClose()
        {
            FlushPendingEdits();
            base.OnClose();
        }

        private void ObserveViewport()
        {
            var position = _surface.ViewPosition;
            var scale = _surface.ViewScale;
            if (position == _observedViewPosition && scale == _observedViewScale)
                return;
            if (_observedViewScale > 0)
                QueueLayoutSave();
            _observedViewPosition = position;
            _observedViewScale = scale;
        }

        private void QueueLayoutSave()
        {
            _layoutDirty = true;
            _layoutSaveDelay = 0.25f;
        }

        private sealed class PipelineSurface : VisjectSurface
        {
            private readonly RenderPipelineGraphWindow _owner;

            public PipelineSurface(RenderPipelineGraphWindow owner, List<GroupArchetype> groups)
                : base(owner, groups: groups)
            {
                _owner = owner;
            }

            protected override void OnPrimaryMenuButtonClick(VisjectCMItem item, List<Box> selectedBoxes)
            {
                if (CanEdit && item.GroupArchetype == _owner._stageGroup && item.NodeArchetype.Tag is string typeName)
                {
                    var position = _rootControl.PointFromParent(ref _cmStartPos);
                    _owner.SpawnStage(typeName, position);
                }
                else if (CanEdit && item.GroupArchetype == RoutingGroup)
                    base.OnPrimaryMenuButtonClick(item, selectedBoxes);
            }

            public override void OnNodeSpawned(SurfaceNode node)
            {
                base.OnNodeSpawned(node);
                if (node is RoutingTools.RerouteNode && !_owner._nodes.ContainsKey(node.ID))
                {
                    _owner._nodes.Add(node.ID, node);
                    node.LocationChanged += _ => _owner.QueueLayoutSave();
                    _owner.SaveGraph();
                }
            }
        }

        private static GroupArchetype CreateStageGroup()
        {
            var types = new List<ScriptType>();
            TypeUtils.GetDerivedTypes(new ScriptType(typeof(RenderPipelineStage)), types);
            types.RemoveAll(type => !type.CanCreateInstance || type.IsAbstract);
            types.Sort((a, b) => string.CompareOrdinal(a.TypeName, b.TypeName));
            var nodes = new List<NodeArchetype>();
            foreach (var type in types)
            {
                nodes.Add(new NodeArchetype
                {
                    TypeID = (ushort)(nodes.Count + 1),
                    Title = type.TypeName == typeof(ReflectionsTracingStage).FullName ? "Screen Space Reflections" : type.Name,
                    SubTitle = type.TypeName,
                    Tag = type.TypeName,
                    Flags = NodeFlags.AllGraphs,
                    Size = new Float2(270, 80),
                    DefaultValues = Array.Empty<object>(),
                });
            }
            return new GroupArchetype
            {
                GroupID = 2,
                Name = "Render Stages",
                Color = Group.Color,
                Archetypes = nodes.ToArray(),
            };
        }

        private void SpawnStage(string typeName, Float2 position)
        {
            uint id = OutputId + 1;
            while (_nodes.ContainsKey(id))
                id++;
            AddStageNode(new RenderPipelineGraphStage { Id = id, TypeName = typeName, Position = position });
            _surface.Select(_nodes[id]);
            SaveGraph();
        }

        private void AddStageNode(RenderPipelineGraphStage record)
        {
            var type = TypeUtils.GetType(record.TypeName);
            var archetype = new NodeArchetype
            {
                TypeID = 3,
                Title = record.TypeName == typeof(ReflectionsTracingStage).FullName ? "Screen Space Reflections" : type == ScriptType.Null ? record.TypeName : type.Name,
                Flags = NodeFlags.AllGraphs | NodeFlags.NoSpawnViaGUI,
                Size = new Float2(270, 80),
            };
            foreach (var registered in _stageGroup.Archetypes)
            {
                if (Equals(registered.Tag, record.TypeName))
                {
                    archetype = registered;
                    break;
                }
            }
            var node = new SurfaceNode(record.Id, _surface.Context, archetype, _stageGroup);
            if (type != ScriptType.Null && type.CanCreateInstance && new ScriptType(typeof(RenderPipelineStage)).IsAssignableFrom(type))
            {
                RenderPipelineStage stage = null;
                try
                {
                    stage = type.CreateInstance() as RenderPipelineStage;
                    if (stage != null)
                    {
                        if (stage is FilterStage filter)
                            filter.TypeID = record.ProxyTypeID ?? "Mesh";
                        if (stage is ZSortingStage sorting)
                            sorting.BackToFront = record.SortBackToFront;
                        stage.Configure(record.Settings ?? string.Empty);
                        stage.Init();
                        AddPorts(node, stage.Inputs, stage.Outputs);
                        if (stage is EnableIfStage condition)
                            AddConditionControls(node, condition);
                        if (stage is BooleanLogicStage logic)
                            AddLogicControls(node, logic);
                        if (stage is DebugDrawStage drawing)
                            AddDebugDrawControls(node, drawing.Enabled, drawing.Categories, true);
                        if (stage is DebugDrawSubmitStage submit)
                            AddDebugDrawControls(node, true, submit.Categories, false);
                        if (stage is UntrustedBoundsDebugStage untrusted)
                            AddUntrustedBoundsControls(node, untrusted);
                        if (stage is GeometryDebugStage geometryDebug)
                            AddGeometryDebugControls(node, geometryDebug);
                        if (stage is GBufferDebugStage debug)
                            AddGBufferDebugControls(node, debug);
                        if (stage is ViewPreparationStage preparation)
                            AddViewPreparationControls(node, preparation);
                        if (stage is LODSelectionStage lod)
                            AddLODControls(node, lod);
                        if (stage is ReflectionsTracingStage tracing)
                            AddReflectionTracingControls(node, tracing);
                        if (stage is TextureCompositeStage composite)
                            AddCompositeControls(node, composite);
                        if (stage is GeometryOcclusionStage geometryOcclusion)
                            AddGeometryOcclusionControls(node, geometryOcclusion);
                        if (stage is ShadowStage shadows)
                            AddShadowControls(node, shadows);
                    }
                }
                catch (Exception ex)
                {
                    Debug.LogWarning("Cannot declare render stage ports for " + record.TypeName + ". " + ex.Message);
                }
                finally
                {
                    if (stage != null)
                        FlaxEngine.Object.Destroy(stage);
                }
            }
            _stages.Add(record);
            AddNode(node, record.Position);
            if (type == new ScriptType(typeof(FilterStage)))
            {
                node.Height += 30;
                var typeID = new FlaxEngine.GUI.TextBox(false, 10, node.Height - 27, node.Width - 20)
                {
                    Text = record.ProxyTypeID ?? "Mesh",
                    TooltipText = "Exact proxy type ID, for example Camera, Mesh or PointLight.",
                    Parent = node,
                };
                _filterTypes.Add(record.Id, typeID);
                typeID.TextChanged += () => SaveGraph();
            }
            if (type == new ScriptType(typeof(ZSortingStage)))
            {
                node.Height += 30;
                var direction = new FlaxEngine.GUI.CheckBox(10, node.Height - 25, record.SortBackToFront)
                {
                    TooltipText = "Sort from far to near instead of near to far.",
                    Parent = node,
                };
                new Label(34, node.Height - 27, node.Width - 44, 22)
                {
                    Text = "Back to front",
                    Parent = node,
                };
                _sortDirections.Add(record.Id, direction);
                direction.StateChanged += _ => SaveGraph();
            }
        }

        private void AddConditionControls(SurfaceNode node, EnableIfStage stage)
        {
            float top=node.Height+4;
            var kind=new FlaxEditor.GUI.ComboBox(10,top,node.Width-20) { Parent=node };
            kind.AddItems(new[] { "Boolean", "Integer / enum", "Float" });
            kind.SelectedIndex=(int)stage.ValueType-(int)RenderGraphResourceType.Boolean;
            var operation=new FlaxEditor.GUI.ComboBox(10,top+26,node.Width-20) { Parent=node };
            operation.AddItems(Enum.GetNames(typeof(RenderPipelineComparison))); operation.SelectedIndex=(int)stage.Comparison;
            var compare=new FloatValueBox(stage.CompareValue,10,top+52,node.Width-20) { Parent=node };
            var matches=new FlaxEngine.GUI.TextBox(false,10,top+78,node.Width-20) { Parent=node, Text=string.Join(", ",stage.MatchValues ?? Array.Empty<int>()), WatermarkText="Match values, e.g. 13, 14, 15" };
            node.Height=top+108;
            _settings[node.ID]=()=> {
                var values=new List<int>();
                foreach (var value in matches.Text.Split(',')) if (int.TryParse(value.Trim(),out int number)) values.Add(number);
                return FlaxEngine.Json.JsonSerializer.Serialize(new Dictionary<string,object> {
                    {"ValueType",(int)RenderGraphResourceType.Boolean+kind.SelectedIndex}, {"Comparison",operation.SelectedIndex}, {"CompareValue",compare.Value}, {"MatchValues",values.ToArray()} });
            };
            kind.SelectedIndexChanged+=_=> {
                var box=FindPort(node.ID,"Value",false);
                if (box!=null) {
                    var port=_ports[box]; port.Type=(RenderGraphResourceType)((int)RenderGraphResourceType.Boolean+kind.SelectedIndex);
                    _ports[box]=port; box.CurrentType=new ScriptType(GetSocketType(port.Type)); box.Text="Value ("+port.Type+")";
                }
                SaveGraph();
            };
            operation.SelectedIndexChanged+=_=>SaveGraph(); compare.ValueChanged+=SaveGraph; matches.EditEnd+=SaveGraph;
        }

        private void AddLogicControls(SurfaceNode node,BooleanLogicStage stage)
        {
            float top=node.Height+4;
            var all=new CheckBox(10,top,stage.RequireAll) { Parent=node };
            new Label(34,top,node.Width-44,22) { Text="Require both (AND); otherwise OR", Parent=node };
            node.Height=top+28;
            _settings[node.ID]=()=>FlaxEngine.Json.JsonSerializer.Serialize(new Dictionary<string,object>{{"RequireAll",all.Checked}});
            all.StateChanged+=_=>SaveGraph();
        }

        private void AddDebugDrawControls(SurfaceNode node, bool isEnabled, RenderPipelineDebugDrawCategory selected, bool drawing)
        {
            float top=node.Height+4;
            var enabled=new CheckBox(10,top,isEnabled) { Parent=node, Visible=drawing };
            new Label(34,top,node.Width-44,22) { Text="Enable debug drawing", Parent=node, Visible=drawing };
            if (drawing) top+=24;
            var values=new[] { RenderPipelineDebugDrawCategory.General, RenderPipelineDebugDrawCategory.PointLights,
                RenderPipelineDebugDrawCategory.SpotLights, RenderPipelineDebugDrawCategory.DirectionalLights,
                RenderPipelineDebugDrawCategory.OtherLights, RenderPipelineDebugDrawCategory.UntrustedBounds };
            var boxes=new CheckBox[values.Length];
            for (int i=0;i<values.Length;i++)
            {
                boxes[i]=new CheckBox(10,top+i*24,(selected&values[i])!=0) { Parent=node };
                new Label(34,top+i*24,node.Width-44,22) { Text=values[i].ToString(), Parent=node };
                boxes[i].StateChanged+=_=>SaveGraph();
            }
            node.Height=top+values.Length*24+4;
            _settings[node.ID]=()=> {
                int mask=0; for (int i=0;i<values.Length;i++) if (boxes[i].Checked) mask|=(int)values[i];
                return FlaxEngine.Json.JsonSerializer.Serialize(new Dictionary<string,object> { {"Enabled",enabled.Checked}, {"Categories",mask} });
            };
            enabled.StateChanged+=_=>SaveGraph();
        }

        private void AddUntrustedBoundsControls(SurfaceNode node, UntrustedBoundsDebugStage stage)
        {
            float top = node.Height + 4;
            var enabled = new CheckBox(10, top, stage.Enabled) { Parent = node };
            new Label(34, top, node.Width - 44, 22) { Text = "Show untrusted bounds", Parent = node };
            new Label(10, top + 26, 110, 22) { Text = "Marker size (cm)", Parent = node };
            var size = new FloatValueBox(stage.MarkerSize, 125, top + 26, node.Width - 135, 0.01f, 1000000, 1) { Parent = node };
            node.Height = top + 54;
            _settings[node.ID] = () => FlaxEngine.Json.JsonSerializer.Serialize(new Dictionary<string, object>
            {
                { "Enabled", enabled.Checked }, { "MarkerSize", size.Value },
            });
            enabled.StateChanged += _ => SaveGraph();
            size.ValueChanged += () => SaveGraph();
        }

        private void AddGeometryDebugControls(SurfaceNode node, GeometryDebugStage stage)
        {
            var top = node.Height + 4;
            var mode = new FlaxEditor.GUI.ComboBox(10, top, node.Width - 20) { Parent = node };
            mode.AddItems(Enum.GetNames(typeof(GeometryDebugMode)));
            mode.SelectedIndex = (int)stage.Mode - (int)GeometryDebugMode.Wireframe;
            node.Height = top + 28;
            _settings[node.ID] = () => FlaxEngine.Json.JsonSerializer.Serialize(new Dictionary<string, object>
            {
                { "Mode", mode.SelectedIndex + (int)GeometryDebugMode.Wireframe },
            });
            mode.SelectedIndexChanged += _ => SaveGraph();
        }

        private void AddGBufferDebugControls(SurfaceNode node, GBufferDebugStage stage)
        {
            float top = node.Height + 4;
            var mode = new FlaxEditor.GUI.ComboBox(10, top, node.Width - 20) { Parent = node };
            mode.AddItems(Enum.GetNames(typeof(GBufferDebugMode)));
            mode.SelectedIndex = (int)stage.Mode;
            new Label(10, top + 26, 110, 22) { Text = "Depth range (cm)", Parent = node };
            var depth = new FloatValueBox(stage.DepthRange, 125, top + 26, node.Width - 135, 1, 100000000, 100) { Parent = node };
            new Label(10, top + 52, 110, 22) { Text = "Motion scale", Parent = node };
            var motion = new FloatValueBox(stage.MotionScale, 125, top + 52, node.Width - 135, 0, 100000, 1) { Parent = node };
            node.Height = top + 80;
            _settings[node.ID] = () => FlaxEngine.Json.JsonSerializer.Serialize(new Dictionary<string, object>
            {
                { "Mode", mode.SelectedIndex }, { "DepthRange", depth.Value }, { "MotionScale", motion.Value },
            });
            mode.SelectedIndexChanged += _ => SaveGraph();
            depth.ValueChanged += () => SaveGraph();
            motion.ValueChanged += () => SaveGraph();
        }

        private void AddReflectionTracingControls(SurfaceNode node, ReflectionsTracingStage stage)
        {
            var top = node.Height + 4;
            var mask = new CheckBox(10, top, stage.GenerateMissMask) { Parent = node };
            new Label(34, top, node.Width - 44, 22) { Text = "Generate screen miss mask", Parent = node };
            node.Height = top + 28;
            _settings[node.ID] = () => FlaxEngine.Json.JsonSerializer.Serialize(new Dictionary<string, object>
            {
                { "GenerateMissMask", mask.Checked },
            });
            mask.StateChanged += _ => SaveGraph();
        }

        private void AddViewPreparationControls(SurfaceNode node, ViewPreparationStage stage)
        {
            float top = node.Height + 4;
            var temporal = new CheckBox(10, top, stage.UseTemporalAA) { Parent = node };
            new Label(34, top, node.Width - 44, 22) { Text = "Allow temporal AA", Parent = node };
            var motion = new CheckBox(10, top + 24, stage.GenerateMotionVectors) { Parent = node };
            new Label(34, top + 24, node.Width - 44, 22) { Text = "Generate motion vectors", Parent = node };
            node.Height = top + 52;
            _settings[node.ID] = () => FlaxEngine.Json.JsonSerializer.Serialize(new Dictionary<string, object>
            {
                { "UseTemporalAA", temporal.Checked }, { "GenerateMotionVectors", motion.Checked },
            });
            temporal.StateChanged += _ => SaveGraph();
            motion.StateChanged += _ => SaveGraph();
        }

        private void AddLODControls(SurfaceNode node, LODSelectionStage stage)
        {
            var top = node.Height + 4;
            var forward = new CheckBox(10, top, stage.Forward) { Parent = node };
            new Label(34, top, node.Width - 44, 22) { Text = "Forward and distortion geometry", Parent = node };
            node.Height = top + 28;
            _settings[node.ID] = () => FlaxEngine.Json.JsonSerializer.Serialize(new Dictionary<string, object>
            {
                { "Forward", forward.Checked },
            });
            forward.StateChanged += _ => SaveGraph();
        }

        private void AddGeometryOcclusionControls(SurfaceNode node, GeometryOcclusionStage stage)
        {
            var top = node.Height + 4;
            var cull = new CheckBox(10, top, stage.CullGeometry)
            {
                TooltipText = "Draw an extra opaque depth prepass and query geometry bounds. Off preserves the prepared viewpoint without adding geometry-culling work.", Parent = node,
            };
            new Label(34, top, node.Width - 44, 22) { Text = "Cull geometry (extra prepass)", Parent = node };
            node.Height += 30;
            _settings[node.ID] = () => FlaxEngine.Json.JsonSerializer.Serialize(new Dictionary<string, object> { { "CullGeometry", cull.Checked } });
            cull.StateChanged += _ => SaveGraph();
        }

        private void AddShadowControls(SurfaceNode node, ShadowStage stage)
        {
            var top = node.Height + 4;
            var distance = new CheckBox(10, top, stage.UseLightShadowDistance)
            {
                TooltipText = "Apply each local light's camera-distance shadow cutoff and fade, regardless of available atlas space.", Parent = node,
            };
            new Label(34, top, node.Width - 44, 22) { Text = "Use light shadow distance", Parent = node };
            var cache = new CheckBox(10, top + 24, stage.CacheDistantShadows)
            {
                TooltipText = "Use 64x64 distant maps; refresh one stationary distant light per view each render. New/moved projections update immediately.", Parent = node,
            };
            new Label(34, top + 24, node.Width - 44, 22) { Text = "Cache distant shadows (64px)", Parent = node };
            new Label(10, top + 48, 120, 22) { Text = "Far distance (cm)", Parent = node };
            var range = new FloatValueBox(stage.DistantShadowDistance, 135, top + 48, node.Width - 145, 0, 10000000, 100) { Parent = node };
            new Label(10, top + 72, 120, 22) { Text = "Debug atlas (px)", Parent = node };
            var atlas = new IntValueBox(stage.DebugAtlasResolution, 135, top + 72, node.Width - 145, 0, 16384, 32)
            {
                TooltipText = "Resolution shown by the Atlas output: 0 selects the highest active level; otherwise use a power of two such as 64, 512 or 1024.", Parent = node,
            };
            new Label(10, top + 96, 120, 22) { Text = "Debug page", Parent = node };
            var page = new IntValueBox(stage.DebugAtlasPage, 135, top + 96, node.Width - 145, 0, 1024) { Parent = node };
            node.Height = top + 124;
            _settings[node.ID] = () => FlaxEngine.Json.JsonSerializer.Serialize(new Dictionary<string, object>
            {
                { "UseLightShadowDistance", distance.Checked }, { "CacheDistantShadows", cache.Checked }, { "DistantShadowDistance", range.Value }, { "DebugAtlasResolution", atlas.Value }, { "DebugAtlasPage", page.Value },
            });
            distance.StateChanged += _ => SaveGraph();
            cache.StateChanged += _ => SaveGraph();
            range.ValueChanged += () => SaveGraph();
            atlas.ValueChanged += () => SaveGraph();
            page.ValueChanged += () => SaveGraph();
        }

        private void AddCompositeControls(SurfaceNode node, TextureCompositeStage stage)
        {
            var top = node.Height + 4;
            FloatValueBox Number(string label, float value, int row, float min, float max)
            {
                new Label(10, top + row * 24, 100, 22) { Text = label, Parent = node };
                return new FloatValueBox(value, 115, top + row * 24, node.Width - 125, min, max, 0.01f) { Parent = node };
            }
            var x = Number("Overlay X", stage.OverlayX, 0, -16, 16);
            var y = Number("Overlay Y", stage.OverlayY, 1, -16, 16);
            var width = Number("Width", stage.OverlayWidth, 2, 0, 16);
            var height = Number("Height", stage.OverlayHeight, 3, 0, 16);
            var opacity = Number("Opacity", stage.Opacity, 4, 0, 1);
            var aspect = new CheckBox(10, top + 5 * 24, stage.PreserveAspect) { Parent = node };
            new Label(34, top + 5 * 24, node.Width - 44, 22) { Text = "Preserve aspect ratio", Parent = node };
            var point = new CheckBox(10, top + 6 * 24, stage.PointSampling) { Parent = node };
            new Label(34, top + 6 * 24, node.Width - 44, 22) { Text = "Point sampling", Parent = node };
            new Label(10, top + 7 * 24, 100, 22) { Text = "Slice (-1: grid)", Parent = node };
            var slice = new IntValueBox(stage.OverlaySlice, 115, top + 7 * 24, node.Width - 125, -1, 2047) { Parent = node };
            node.Height = top + 8 * 24 + 4;
            _settings[node.ID] = () => FlaxEngine.Json.JsonSerializer.Serialize(new Dictionary<string, object>
            {
                { "OverlayX", x.Value }, { "OverlayY", y.Value }, { "OverlayWidth", width.Value }, { "OverlayHeight", height.Value },
                { "Opacity", opacity.Value }, { "PreserveAspect", aspect.Checked }, { "PointSampling", point.Checked }, { "OverlaySlice", slice.Value },
            });
            foreach (var number in new[] { x, y, width, height, opacity })
                number.ValueChanged += () => SaveGraph();
            aspect.StateChanged += _ => SaveGraph();
            point.StateChanged += _ => SaveGraph();
            slice.ValueChanged += () => SaveGraph();
        }

        private void AddPorts(SurfaceNode node, RenderStageResource[] inputs, RenderStageResource[] outputs)
        {
            int id = 0;
            AddPorts(node, inputs, false, ref id);
            AddPorts(node, outputs, true, ref id);
        }

        private void AddPorts(SurfaceNode node, RenderStageResource[] ports, bool output, ref int id)
        {
            var seen = new HashSet<string>(StringComparer.Ordinal);
            int row = 0;
            foreach (var port in ports ?? Array.Empty<RenderStageResource>())
            {
                if (id == 256)
                    break;
                if (string.IsNullOrEmpty(port.Name) || string.IsNullOrEmpty(port.SharedResourceName) || !seen.Add(port.Name))
                    continue;
                var type = GetSocketType(port.Type);
                if (type == null)
                    continue;
                var label = (string.IsNullOrEmpty(port.DisplayName) ? port.Name : port.DisplayName) + " (" + (string.IsNullOrEmpty(port.TypeTag) ? port.Type.ToString() : port.TypeTag) + ")";
                Box box = output
                    ? new OutputBox(node, NodeElementArchetype.Factory.Output(row, label, type, id))
                    : new InputBox(node, NodeElementArchetype.Factory.Input(row, label, true, type, id));
                box.TooltipText = port.SharedResourceName;
                node.AddElement(box);
                _ports.Add(box, port);
                id++;
                row++;
            }
        }

        private static Type GetSocketType(RenderGraphResourceType type)
        {
            switch (type)
            {
            case RenderGraphResourceType.Boolean:
                return typeof(bool);
            case RenderGraphResourceType.Integer:
                return typeof(int);
            case RenderGraphResourceType.Float:
                return typeof(float);
            case RenderGraphResourceType.DataProxies:
                return typeof(IntPtr[]);
            case RenderGraphResourceType.RenderTarget:
            case RenderGraphResourceType.Texture:
            case RenderGraphResourceType.CubeTexture:
            case RenderGraphResourceType.VolumeTexture:
                return typeof(GPUTexture);
            case RenderGraphResourceType.GBuffer:
                return typeof(RenderBuffers);
            case RenderGraphResourceType.DebugDraw:
            case RenderGraphResourceType.ViewSettings:
            case RenderGraphResourceType.WorldLighting:
            case RenderGraphResourceType.SelectedGeometry:
            case RenderGraphResourceType.DrawBatches:
            case RenderGraphResourceType.GeometryVisibility:
            case RenderGraphResourceType.LightVisibility:
            case RenderGraphResourceType.Shadows:
            case RenderGraphResourceType.Viewpoint:
                return typeof(IntPtr);
            case RenderGraphResourceType.Buffer:
                return typeof(GPUBuffer);
            default:
                return null;
            }
        }

        private void AddNode(SurfaceNode node, Float2 position)
        {
            _nodes.Add(node.ID, node);
            _surface.Nodes.Add(node);
            _surface.Context.OnControlLoaded(node, SurfaceNodeActions.Load);
            node.OnSurfaceLoaded(SurfaceNodeActions.Load);
            _surface.Context.OnControlSpawned(node, SurfaceNodeActions.Load);
            node.Location = position;
            node.ResizeAuto();
            node.LocationChanged += _ => QueueLayoutSave();
        }

        private Box FindPort(uint nodeId, string name, bool output)
        {
            if (name == "Value" && _nodes.TryGetValue(nodeId, out var route) && route is RoutingTools.RerouteNode)
                return route.GetBox(output ? 1 : 0);
            foreach (var pair in _ports)
            {
                if (pair.Key.ParentNode.ID == nodeId && (pair.Key is OutputBox) == output && pair.Value.Name == name)
                    return pair.Key;
            }
            return null;
        }

        private bool TryGetSource(Box source, out RenderStageResource port)
        {
            var visited = new HashSet<uint>();
            while (source.ParentNode is RoutingTools.RerouteNode)
            {
                if (!visited.Add(source.ParentNode.ID)) break;
                var input = source.ParentNode.GetBox(0);
                if (input.Connections.Count != 1) break;
                source = input.Connections[0];
            }
            return _ports.TryGetValue(source, out port);
        }

        private bool CompatibleTarget(RenderStageResource source, Box target)
        {
            if (target == _output)
                return source.Type >= RenderGraphResourceType.RenderTarget && source.Type <= RenderGraphResourceType.Buffer;
            return _ports.TryGetValue(target, out var port) && source.Type == port.Type
                && (string.Equals(source.TypeTag ?? string.Empty, port.TypeTag ?? string.Empty, StringComparison.Ordinal)
                    || (source.Type == RenderGraphResourceType.DataProxies && (string.IsNullOrEmpty(source.TypeTag) || string.IsNullOrEmpty(port.TypeTag))));
        }

        private bool CheckRouteTargets(SurfaceNode route, Box source, RenderStageResource? port, HashSet<uint> visited)
        {
            if (!visited.Add(route.ID)) return false;
            if (route == source.ParentNode) return false;
            foreach (var target in route.GetBox(1).Connections)
            {
                if (target.ParentNode is RoutingTools.RerouteNode)
                {
                    if (!CheckRouteTargets(target.ParentNode, source, port, visited)) return false;
                }
                else if (port.HasValue && !CompatibleTarget(port.Value, target)) return false;
            }
            visited.Remove(route.ID);
            return true;
        }

        private bool CanConnect(Box source, Box target)
        {
            if (source.ParentNode == target.ParentNode) return false;
            bool known = TryGetSource(source, out var port);
            if (target.ParentNode is RoutingTools.RerouteNode)
                return CheckRouteTargets(target.ParentNode, source, known ? port : (RenderStageResource?)null, new HashSet<uint>());
            // Unfed routes acquire a concrete resource contract when their input connects.
            return known ? CompatibleTarget(port, target) : source.ParentNode is RoutingTools.RerouteNode;
        }

        private void OnConnected(IConnectionInstigator first, IConnectionInstigator second)
        {
            var source = first as OutputBox ?? second as OutputBox;
            var target = first as InputBox ?? second as InputBox;
            if (source == null || target == null)
                return;
            if (!CanConnect(source, target))
            {
                _editingConnection = true;
                source.BreakConnection(target);
                _editingConnection = false;
            }
            SaveGraph();
        }

        private void OnDisconnected(IConnectionInstigator first, IConnectionInstigator second)
        {
            if (!_editingConnection)
                SaveGraph();
        }

        private void OnDeleted(SurfaceNode node)
        {
            _nodes.Remove(node.ID);
            _filterTypes.Remove(node.ID);
            _sortDirections.Remove(node.ID);
            _settings.Remove(node.ID);
            _stages.RemoveAll(stage => stage.Id == node.ID);
            var removedPorts = new List<Box>();
            foreach (var pair in _ports)
            {
                if (pair.Key.ParentNode == node)
                    removedPorts.Add(pair.Key);
            }
            foreach (var port in removedPorts)
                _ports.Remove(port);
            SaveGraph();
        }

        private void SaveGraph()
        {
            var links = new List<RenderPipelineGraphLink>();
            foreach (var pair in _ports)
            {
                if (pair.Key is InputBox input)
                    SaveLink(links, input, pair.Value.Name);
            }
            foreach (var route in _nodes.Values.OfType<RoutingTools.RerouteNode>())
                SaveLink(links, (InputBox)route.GetBox(0), "Value");
            SaveLink(links, _output, string.Empty);
            _graph.Links = links.ToArray();
            _graph.OutputResource = _output.Connections.Count == 1 && _output.Connections[0].ParentNode.ID == WorldId
                ? _ports[_output.Connections[0]].Name
                : string.Empty;
            SaveLayout();
        }

        private void SaveLayout()
        {
            var stages = _stages.ToArray();
            for (int i = 0; i < stages.Length; i++)
            {
                stages[i].Position = _nodes[stages[i].Id].Location;
                if (_settings.TryGetValue(stages[i].Id, out var settings))
                    stages[i].Settings = settings();
                if (_filterTypes.TryGetValue(stages[i].Id, out var typeID))
                    stages[i].ProxyTypeID = typeID.Text;
                if (_sortDirections.TryGetValue(stages[i].Id, out var direction))
                    stages[i].SortBackToFront = direction.Checked;
            }

            _graph.ParametersPosition = _nodes[ParametersId].Location;
            _graph.WorldPosition = _nodes[WorldId].Location;
            _graph.EditorWorldPosition = _nodes[EditorWorldId].Location;
            _graph.OutputPosition = _nodes[OutputId].Location;
            _graph.ViewPosition = _observedViewPosition = _surface.ViewPosition;
            _graph.ViewScale = _observedViewScale = _surface.ViewScale;
            _layoutDirty = false;
            _graph.StageNodes = stages;
            _graph.RerouteNodes = _nodes.Values.OfType<RoutingTools.RerouteNode>()
                .Select(node => new RenderPipelineGraphReroute { Id = node.ID, Position = node.Location }).ToArray();
            _save(_graph);
        }

        private void SaveLink(List<RenderPipelineGraphLink> links, InputBox input, string name)
        {
            if (input.Connections.Count == 1 && (input.Connections[0].ParentNode is RoutingTools.RerouteNode || _ports.ContainsKey(input.Connections[0])))
            {
                links.Add(new RenderPipelineGraphLink
                {
                    Source = input.Connections[0].ParentNode.ID,
                    SourcePort = input.Connections[0].ParentNode is RoutingTools.RerouteNode ? "Value" : _ports[input.Connections[0]].Name,
                    Target = input.ParentNode.ID,
                    TargetPort = name,
                });
            }
        }

        public Asset SurfaceAsset => null;
        public string SurfaceName => Title;
        public byte[] SurfaceData { get; set; }
        public VisjectSurfaceContext ParentContext => null;
        public Undo Undo => null;
        public void OnContextCreated(VisjectSurfaceContext context) { }
        public void OnSurfaceEditedChanged() { }
        public void OnSurfaceGraphEdited() { }
        public void OnSurfaceClose() => Close();
    }
}
