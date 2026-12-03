// Copyright (c) Wojciech Figat. All rights reserved.

using System;
using System.Collections.Generic;
using FlaxEditor.Content;
using FlaxEditor.CustomEditors;
using FlaxEditor.GUI;
using FlaxEngine;
using FlaxEngine.GUI;

namespace FlaxEditor.Windows.Assets
{
    /// <summary>Edits render pipeline settings and compositor graphs.</summary>
    public sealed class RenderPipelineWindow : AssetEditorWindowBase<JsonAsset>
    {
        private readonly CustomEditorPresenter _presenter;
        private readonly Undo _undo;
        private readonly ToolStripButton _saveButton;
        private readonly ToolStripButton _undoButton;
        private readonly ToolStripButton _redoButton;
        private readonly List<RenderPipelineGraphWindow> _graphs = new List<RenderPipelineGraphWindow>();
        private RenderPipeline _pipeline;

        /// <summary>The pipeline instance being edited.</summary>
        public RenderPipeline Instance => _pipeline;

        /// <inheritdoc />
        public RenderPipelineWindow(Editor editor, AssetItem item)
            : base(editor, item)
        {
            _undo = new Undo();
            _undo.UndoDone += OnUndoRedo;
            _undo.RedoDone += OnUndoRedo;

            var input = Editor.Options.Options.Input;
            _saveButton = _toolstrip.AddButton(editor.Icons.Generic_Save, Save).LinkTooltip("Save", ref input.Save);
            _toolstrip.AddSeparator();
            _undoButton = _toolstrip.AddButton(editor.Icons.Generic_Undo, UndoGraphEdit).LinkTooltip("Undo", ref input.Undo);
            _redoButton = _toolstrip.AddButton(editor.Icons.Generic_Redo, RedoGraphEdit).LinkTooltip("Redo", ref input.Redo);

            var panel = new Panel
            {
                AnchorPreset = AnchorPresets.StretchAll,
                Offsets = new Margin(0, 0, _toolstrip.Bottom, 0),
                ScrollBars = ScrollBars.Vertical,
                Parent = this,
            };
            _presenter = new CustomEditorPresenter(_undo, "Loading...");
            _presenter.Panel.Parent = panel;
            _presenter.Modified += MarkAsEdited;
            _presenter.AfterLayout += OnPresenterAfterLayout;
            InputActions.Add(options => options.Undo, UndoGraphEdit);
            InputActions.Add(options => options.Redo, RedoGraphEdit);
        }

        private void UndoGraphEdit()
        {
            CloseGraphs();
            _undo.PerformUndo();
        }

        private void RedoGraphEdit()
        {
            CloseGraphs();
            _undo.PerformRedo();
        }

        private void OnUndoRedo(IUndoAction action)
        {
            MarkAsEdited();
            _presenter.BuildLayoutOnUpdate();
            UpdateToolstrip();
        }

        private void OnPresenterAfterLayout(LayoutElementsContainer layout)
        {
            if (_pipeline == null)
                return;
            var graphs = _pipeline.CompositorGraphs;
            AddRouteSelector(layout,graphs,false);
            AddRouteSelector(layout,graphs,true);
            for (int i = 0; i < graphs.Length; i++)
            {
                int index = i;
                string name = GetCompositorName(graphs[i], i);
                var group = layout.Group($"{i + 1}: {name}");
                var nameBox = group.TextBox().TextBox;
                nameBox.Text = graphs[i].Name ?? string.Empty;
                nameBox.WatermarkText = "Compositor name";
                nameBox.EditEnd += () => RenameCompositor(index, nameBox.Text);
                var open = group.Button("Open Graph").Button;
                open.Tag = $"OpenCompositorGraph{index}";
                open.Clicked += () => OpenGraph(index, GetCompositorName(_pipeline.CompositorGraphs[index], index));
                group.Button("Edit Parameters").Button.Clicked += () => OpenParameters(index);
                group.Button("Duplicate Compositor").Button.Clicked += () => DuplicateCompositor(index);
                group.Button("Remove Compositor").Button.Clicked += () => RemoveCompositor(index);
            }
            layout.Button("Add Compositor").Button.Clicked += AddCompositor;
        }

        private void AddRouteSelector(LayoutElementsContainer layout,RenderPipelineCompositorGraph[] graphs,bool editor)
        {
            var selector=layout.ComboBox(editor?"Editor Compositor":"Game Compositor").ComboBox;
            selector.Tag=editor?"EditorCompositor":"GameCompositor";
            foreach (var graph in graphs) selector.AddItem(graph.Name);
            string selected=editor?_pipeline.EditorCompositor:_pipeline.GameCompositor;
            selector.SelectedIndex=Array.FindIndex(graphs,g=>g.Name==selected);
            selector.SelectedIndexChanged+=box=> {
                if (_pipeline==null || box.SelectedIndex<0) return;
                FlushGraphs();
                using (new UndoBlock(_undo,_pipeline,"Select Compositor Route")) {
                    if (editor) _pipeline.EditorCompositor=graphs[box.SelectedIndex].Name;
                    else { _pipeline.GameCompositor=graphs[box.SelectedIndex].Name; _pipeline.ActiveCompositorIndex=box.SelectedIndex; }
                }
                MarkAsEdited();
            };
        }

        private void OpenParameters(int index)
        {
            CloseGraphs();
            var pipeline=_pipeline; var graph=pipeline.CompositorGraphs[index];
            Editor.Windows.Open(new RenderPipelineParametersWindow(Editor,graph,(groups,parameters)=> {
                if (!ReferenceEquals(_pipeline,pipeline)) return;
                CloseGraphs();
                var graphs=pipeline.CompositorGraphs;
                if (index>=graphs.Length || graphs[index].Name!=graph.Name) return;
                using (new UndoBlock(_undo,pipeline,"Edit Compositor Parameters")) {
                    graphs[index].ParameterGroups=groups; graphs[index].Parameters=parameters; pipeline.CompositorGraphs=graphs;
                }
                MarkAsEdited();
            }));
        }

        private static string GetCompositorName(RenderPipelineCompositorGraph graph, int index)
        {
            return string.IsNullOrEmpty(graph.Name) ? $"Compositor {index + 1}" : graph.Name;
        }

        private void RenameCompositor(int index, string name)
        {
            if (_pipeline == null || IsDisposing)
                return;
            var graphs = _pipeline.CompositorGraphs;
            if (index >= graphs.Length || graphs[index].Name == name)
                return;
            CloseGraphs();
            graphs = _pipeline.CompositorGraphs;
            using (new UndoBlock(_undo, _pipeline, "Rename Compositor"))
            {
                string previous=graphs[index].Name;
                graphs[index].Name = name;
                if (_pipeline.GameCompositor==previous) _pipeline.GameCompositor=name;
                if (_pipeline.EditorCompositor==previous) _pipeline.EditorCompositor=name;
                if (_pipeline.ProbeCaptureCompositor==previous) _pipeline.ProbeCaptureCompositor=name;
                _pipeline.CompositorGraphs = graphs;
            }
            MarkAsEdited();
            _presenter.BuildLayoutOnUpdate();
        }

        private void AddCompositor()
        {
            CloseGraphs();
            var graphs = _pipeline.CompositorGraphs;
            Array.Resize(ref graphs, graphs.Length + 1);
            graphs[graphs.Length - 1].Name = $"Compositor {graphs.Length}";
            using (new UndoBlock(_undo, _pipeline, "Add Compositor"))
                _pipeline.CompositorGraphs = graphs;
            MarkAsEdited();
            _presenter.BuildLayoutOnUpdate();
        }

        private void DuplicateCompositor(int index)
        {
            CloseGraphs();
            var graphs = _pipeline.CompositorGraphs;
            if (index < 0 || index >= graphs.Length)
                return;
            var copy = graphs[index];
            string name = GetCompositorName(copy, index) + " Copy";
            string uniqueName = name;
            int suffix = 2;
            while (Array.Exists(graphs, graph => graph.Name == uniqueName))
                uniqueName = name + " " + suffix++;
            copy.Name = uniqueName;
            Array.Resize(ref graphs, graphs.Length + 1);
            graphs[graphs.Length - 1] = copy;
            using (new UndoBlock(_undo, _pipeline, "Duplicate Compositor"))
                _pipeline.CompositorGraphs = graphs;
            MarkAsEdited();
            _presenter.BuildLayoutOnUpdate();
        }

        private void RemoveCompositor(int index)
        {
            CloseGraphs();
            var graphs = new List<RenderPipelineCompositorGraph>(_pipeline.CompositorGraphs);
            if (index >= graphs.Count)
                return;
            int active = _pipeline.ActiveCompositorIndex;
            graphs.RemoveAt(index);
            if (index < active)
                active--;
            active = graphs.Count == 0 ? 0 : Math.Min(active, graphs.Count - 1);
            using (new UndoBlock(_undo, _pipeline, "Remove Compositor"))
            {
                _pipeline.CompositorGraphs = graphs.ToArray();
                _pipeline.ActiveCompositorIndex = active;
            }
            MarkAsEdited();
            _presenter.BuildLayoutOnUpdate();
        }

        private void OpenGraph(int index, string name)
        {
            // Flush pending edits before a second window can edit the same compositor.
            CloseGraphs();
            var pipeline = _pipeline;
            var graphs = pipeline.CompositorGraphs;
            if (index >= graphs.Length)
                return;
            string graphName = graphs[index].Name;
            var window = new RenderPipelineGraphWindow(Editor, pipeline.GetResourceTypes(), pipeline.GetEditorResourceTypes(), name, graphs[index], graph =>
            {
                if (!ReferenceEquals(_pipeline, pipeline))
                    return;
                var current = pipeline.CompositorGraphs;
                if (index >= current.Length || current[index].Name != graphName)
                    return;
                using (new UndoBlock(_undo, pipeline, "Edit Render Pipeline Graph"))
                {
                    current[index] = graph;
                    pipeline.CompositorGraphs = current;
                }
                MarkAsEdited();
            });
            _graphs.Add(window);
            Editor.Windows.Open(window);
        }

        private void FlushGraphs()
        {
            foreach (var window in _graphs.ToArray())
            {
                if (!window.IsDisposing)
                    window.FlushPendingEdits();
            }
        }

        /// <inheritdoc />
        protected override bool OnClosing(ClosingReason reason)
        {
            FlushGraphs();
            return base.OnClosing(reason);
        }

        private void CloseGraphs()
        {
            var windows = _graphs.ToArray();
            _graphs.Clear();
            foreach (var window in windows)
            {
                if (!window.IsDisposing)
                    window.Close();
            }
        }

        /// <inheritdoc />
        protected override void OnAssetLoaded()
        {
            CloseGraphs();
            _pipeline = Asset.Instance as RenderPipeline;
            _presenter.NoSelectionText = "Failed to load render pipeline.";
            _presenter.Select(_pipeline);
            _undo.Clear();
            ClearEditedFlag();
            base.OnAssetLoaded();
        }

        /// <inheritdoc />
        public override void Save()
        {
            FlushGraphs();
            if (!IsEdited || _pipeline == null || _asset.WaitForLoaded())
                return;
            if (Editor.SaveJsonAsset(_item.Path, _pipeline))
            {
                Editor.LogError("Cannot save render pipeline asset.");
                return;
            }
            ClearEditedFlag();
        }

        /// <inheritdoc />
        protected override void UpdateToolstrip()
        {
            _saveButton.Enabled = IsEdited;
            _undoButton.Enabled = _undo.CanUndo;
            _redoButton.Enabled = _undo.CanRedo;
            base.UpdateToolstrip();
        }

        /// <inheritdoc />
        protected override void DiscardChanges()
        {
            CloseGraphs();
            Asset?.ClearInstance();
            _pipeline = null;
            base.DiscardChanges();
        }

        /// <inheritdoc />
        protected override void OnScriptsReloadBegin()
        {
            Close(ClosingReason.ScriptsReload);
        }

        /// <inheritdoc />
        public override void OnDestroy()
        {
            if (IsDisposing)
                return;
            CloseGraphs();
            _pipeline = null;
            base.OnDestroy();
        }
    }
}
