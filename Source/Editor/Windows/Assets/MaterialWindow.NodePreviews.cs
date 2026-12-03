// Copyright (c) Wojciech Figat. All rights reserved.

using System;
using System.Collections.Generic;
using System.Linq;
using System.Threading.Tasks;
using FlaxEditor.Surface;
using FlaxEditor.Viewport.Previews;
using FlaxEngine;

namespace FlaxEditor.Windows.Assets
{
    public sealed partial class MaterialWindow
    {
        private sealed class NodePreviewControl : MaterialPreview
        {
            private DateTime _lastDraw;
            internal bool RecentlyDrawn => DateTime.UtcNow - _lastDraw < TimeSpan.FromSeconds(0.5);
            internal NodePreviewControl() : base(false)
            {
                _disableInputUpdate = true;
                AnchorPreset = FlaxEngine.GUI.AnchorPresets.TopLeft;
                Size = new Float2(128);
                CustomResolution = new Int2(128);
            }
            public override void DrawSelf()
            {
                _lastDraw = DateTime.UtcNow;
                base.DrawSelf();
            }
            protected override bool CanSkipRendering() => !RecentlyDrawn || base.CanSkipRendering();
        }

        private sealed class NodePreview
        {
            internal SurfaceNode Node;
            internal int Output;
            internal NodePreviewControl Control;
            internal readonly MaterialPreviewParameters Parameters = new MaterialPreviewParameters();
            internal byte[] Surface;
            internal int Revision;
            internal int Requested;
            internal DateTime CompileAfter;
            internal MaterialInfo Info;
            internal Task<PreviewCompilation> Compilation;
            internal PreviewCompilation Loading;
        }

        private readonly Dictionary<uint, NodePreview> _nodePreviews = new Dictionary<uint, NodePreview>();
        private const int MaxNodePreviews = 4;

        internal bool IsNodePreviewEnabled(SurfaceNode node, int output) => _nodePreviews.TryGetValue(node.ID, out var state) && state.Output == output;

        internal void ToggleNodePreview(SurfaceNode node, int output)
        {
            if (_nodePreviews.TryGetValue(node.ID, out var previous))
            {
                _nodePreviews.Remove(node.ID);
                previous.Control.Dispose();
                node.ResizeAuto();
                if (previous.Output == output) return;
            }
            if (_nodePreviews.Count >= MaxNodePreviews)
            {
                var oldest = _nodePreviews.Values.First();
                _nodePreviews.Remove(oldest.Node.ID);
                oldest.Control.Dispose();
                oldest.Node.ResizeAuto();
            }
            var control = new NodePreviewControl
            {
                Location = new Float2(8, node.Height - 3),
                Parent = node,
            };
            var state = new NodePreview { Node = node, Output = output, Control = control };
            _nodePreviews.Add(node.ID, state);
            node.ResizeAuto();
            RefreshNodePreview(state);
        }

        private void RefreshNodePreview(NodePreview state)
        {
            var source = _surfaceSnapshot ?? SurfaceData;
            if (source == null) return;
            try
            {
                FillMaterialInfo(out var info);
                if (state.Surface != null && state.Info.Equals(info) && state.Parameters.TryUpdateValues(_surface))
                {
                    state.Parameters.Apply(state.Control.Material as Material);
                    return;
                }
                var graph = state.Parameters.Build(source, state.Node.ID, state.Output);
                if (state.Surface == null || !state.Surface.SequenceEqual(graph) || !state.Info.Equals(info))
                {
                    state.Surface = graph;
                    state.Info = info;
                    state.Revision++;
                    state.CompileAfter = DateTime.UtcNow.AddMilliseconds(150);
                }
                state.Parameters.Apply(state.Control.Material as Material);
            }
            catch (Exception ex)
            {
                Editor.LogError("Cannot prepare node preview: " + ex.Message);
            }
        }

        private void RefreshNodePreviews()
        {
            foreach (var state in _nodePreviews.Values)
                if (!state.Node.IsDisposing && _surface.Nodes.Contains(state.Node)) RefreshNodePreview(state);
        }

        private void UpdateNodePreviews()
        {
            UpdateTextureBake();
            foreach (var state in _nodePreviews.Values.ToArray())
            {
                if (state.Node.IsDisposing || !_surface.Nodes.Contains(state.Node))
                {
                    state.Control.Dispose();
                    _nodePreviews.Remove(state.Node.ID);
                    continue;
                }
                if (state.Compilation != null && state.Compilation.IsCompleted)
                {
                    var result = state.Compilation.Result;
                    state.Compilation = null;
                    if (result.Revision == state.Revision && result.Material)
                    {
                        result.Material.Reload();
                        state.Loading = result;
                    }
                    else if (result.Error != null) Editor.LogError(result.Error.ToString());
                }
                if (state.Loading != null && (state.Loading.Material.IsLoaded || state.Loading.Material.LastLoadFailed))
                {
                    var result = state.Loading;
                    state.Loading = null;
                    if (result.Revision == state.Revision && result.Material.IsLoaded)
                    {
                        state.Parameters.Apply(result.Material);
                        state.Control.Material = result.Material;
                    }
                    else if (result.Revision == state.Revision) Editor.LogError("Cannot compile node preview. See shader errors in the log.");
                }
                // Compile one node at a time, and only while its thumbnail is visible.
                if (state.Control.RecentlyDrawn && state.Surface != null && state.Requested != state.Revision && DateTime.UtcNow >= state.CompileAfter &&
                    _previewCompilation == null && _loadingPreview == null && !_nodePreviews.Values.Any(x => x.Compilation != null || x.Loading != null))
                {
                    var source = state.Surface;
                    var info = state.Info;
                    var revision = state.Revision;
                    var path = _asset.Path;
                    state.Requested = revision;
                    state.Compilation = Task.Run(() => CompilePreview(path, source, info, revision));
                }
            }
        }

        private void ClearNodePreviews()
        {
            foreach (var state in _nodePreviews.Values) state.Control.Dispose();
            _nodePreviews.Clear();
        }
    }
}
