// Copyright (c) Wojciech Figat. All rights reserved.
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using FlaxEditor.CustomEditors;
using FlaxEditor.CustomEditors.Editors;
using FlaxEditor.Gizmo;
using FlaxEditor.GUI.Tabs;
using FlaxEditor.SceneGraph;
using FlaxEditor.Viewport.Modes;
using FlaxEngine;
using FlaxEngine.GUI;
using FlaxEngine.Utilities;
using Object = FlaxEngine.Object;
namespace FlaxEditor.Tools
{
    /// <summary>Object texture painting mode for linear RGBA material masks.</summary>
    [HideInEditor]
    public sealed class TexturePaintingTab : Tab
    {
        [CustomEditor(typeof(SettingsEditor))]
        public sealed class Settings
        {
            [HideInEditor] public TexturePaintingTab Tab;
            [EditorOrder(0), EditorDisplay("Target"), Tooltip("Existing mask to edit. Leave empty to create a new mask.")] public Texture Texture;
            [EditorOrder(1), EditorDisplay("Target"), Limit(16, 8192)] public int Resolution = 1024;
            [EditorOrder(2), EditorDisplay("Target"), Limit(0, 3)] public int UVChannel;
            [EditorOrder(3), EditorDisplay("Target"), Limit(0, 255)] public int MaterialSlot;
            [EditorOrder(4), EditorDisplay("Target"), Tooltip("Public Texture parameter to preview and bind the mask on this object.")] public string Parameter = "Mask";
            [EditorOrder(10), EditorDisplay("Brush"), Limit(.01f, 100000)] public float Radius = 25;
            [EditorOrder(11), EditorDisplay("Brush"), Limit(0, 1)] public float Strength = 1;
            [EditorOrder(12), EditorDisplay("Brush"), Limit(0, 1)] public float Falloff = .5f;
            [EditorOrder(13), EditorDisplay("Brush")] public Color Color = Color.White;
            [EditorOrder(14), EditorDisplay("Brush")] public TexturePaintDocument.Channels Channels = TexturePaintDocument.Channels.Red;
            [EditorOrder(15), EditorDisplay("Brush"), Tooltip("Paint both sides of nearby thin geometry.")] public bool PaintBackfaces;
        }
        private sealed class SettingsEditor : GenericEditor
        {
            public override void Initialize(LayoutElementsContainer layout)
            {
                base.Initialize(layout);
                var tab = ((Settings)Values[0]).Tab;
                layout.Button("Start / change paint target").Button.Clicked += tab.Begin;
                layout.Button("Fill selected channels").Button.Clicked += () =>
                {
                    if (tab.Document == null) return;
                    var before = (byte[])tab.Document.Pixels.Clone();
                    tab.Document.Fill(tab.Options.Color, tab.Options.Channels);
                    Editor.Instance.Undo.AddAction(new TexturePaintStroke(tab.Document, before));
                };
                layout.Button("Save mask").Button.Clicked += tab.Save;
                layout.Button("Discard mask changes").Button.Clicked += () => tab.Document?.Discard();
                layout.Label("Select a model. Paint with LMB; Ctrl erases.");
            }
        }
        internal readonly Settings Options;
        internal TexturePaintDocument Document;
        internal StaticModel Model;
        internal MeshDataCache Meshes = new MeshDataCache();
        private readonly Editor _editor;
        private CustomEditorPresenter _presenter;
        private TexturePaintingMode _mode;
        private MaterialBase _original;
        private MaterialInstance _preview;
        private int _slot;
        private bool _previewVisible;
        private string _parameter;
        internal int ActiveMaterialSlot => _slot;
        internal int ActiveUV { get; private set; }
        private Texture _target;
        public TexturePaintingTab(SpriteHandle icon, Editor editor) : base(string.Empty, icon)
        {
            TooltipText = "Texture painting"; _editor = editor; Options = new Settings { Tab = this };
            var panel = new Panel(ScrollBars.Vertical) { AnchorPreset = AnchorPresets.StretchAll, Offsets = Margin.Zero, Parent = this };
            _presenter = new CustomEditorPresenter(null); _presenter.Panel.Parent = panel; _presenter.Select(Options);
        }
        private void Begin()
        {
            try
            {
                if (Document != null && Document.Dirty) throw new InvalidOperationException("Save or discard the current mask before changing targets.");
                var actor = _editor.SceneEditing.Selection.OfType<ActorNode>().Select(n => n.Actor).OfType<StaticModel>().FirstOrDefault();
                if (!actor || !actor.Model || !actor.Model.IsLoaded) throw new InvalidOperationException("Select a loaded model first.");
                int slot = Options.MaterialSlot;
                if (slot < 0 || slot >= actor.Entries.Length) throw new InvalidOperationException("Invalid material slot.");
                var material = actor.GetMaterial(slot);
                if (!material || material.GetParameter(Options.Parameter) == null || material.GetParameter(Options.Parameter).ParameterType != MaterialParameterType.Texture) throw new InvalidOperationException("The selected material needs a public Texture parameter named '" + Options.Parameter + "'.");
                byte[] pixels = null; int width = Options.Resolution, height = width;
                if (Options.Texture)
                {
                    if (TextureTools.ReadRGBA(Options.Texture, out pixels)) throw new InvalidOperationException("Cannot read the mask texture.");
                    width = Options.Texture.Width; height = Options.Texture.Height;
                }
                var document = new TexturePaintDocument(width, height, pixels);
                Restore(); Document?.Dispose(); Document = document;
                Model = actor; _slot = slot; ActiveUV = Options.UVChannel; _parameter = Options.Parameter; _original = material; _target = Options.Texture;
                Object.Destroy(_preview); _preview = material.CreateVirtualInstance();
                _preview.SetParameterValue(_parameter, Document.Preview);
                Model.SetMaterial(_slot, _preview); _previewVisible = true;
                Meshes.RequestMeshData(actor.Model);
            }
            catch (Exception ex) { Editor.LogError("Texture paint: " + ex.Message); }
        }
        private void Restore()
        {
            if (_previewVisible && Model && _original) Model.SetMaterial(_slot, _original);
            _previewVisible = false;
        }
        private void OnSceneSaving(Scene scene, Guid id) { if (Model && Model.Scene == scene) Restore(); }
        private void OnSceneSaved(Scene scene, Guid id)
        {
            if (Model && Model.Scene == scene && _preview && _mode?.Owner?.Gizmos.ActiveMode == _mode) { Model.SetMaterial(_slot, _preview); _previewVisible = true; }
        }
        private void Save()
        {
            if (Document == null) return;
            try
            {
                string path = _target?.Path;
                bool created = string.IsNullOrEmpty(path);
                if (created)
                {
                    if (FileSystem.ShowSaveFileDialog(_editor.Windows.MainWindow, null, "Texture (*.flax)\0*.flax\0", false, "Save painted RGBA mask", out var paths) || paths == null || paths.Length == 0) return;
                    path = paths[0]; if (!path.EndsWith(".flax", StringComparison.OrdinalIgnoreCase)) path += ".flax";
                    if (File.Exists(path)) throw new InvalidOperationException("Choose a new path or select an existing mask before starting to paint.");
                }
                var asset = _target ?? Document.Preview;
                if (TextureTools.SaveRGBA(asset, path, Document.Width, Document.Height, Document.Pixels)) throw new IOException("Cannot save mask texture.");
                _target = FlaxEngine.Content.LoadAsync<Texture>(path); _target.Reload(); Options.Texture = _target;
                if (created && Model)
                {
                    var instance = _original.CreateVirtualInstance();
                    instance.SetParameterValue(_parameter, _target);
                    string materialPath = Path.Combine(Path.GetDirectoryName(path), Path.GetFileNameWithoutExtension(path) + "_" + Guid.NewGuid().ToString("N").Substring(0, 8) + ".flax");
                    if (instance.Save(materialPath)) { Object.Destroy(instance); throw new IOException("Mask saved, but its object material instance could not be saved."); }
                    _original = FlaxEngine.Content.LoadAsync<MaterialInstance>(materialPath);
                    Object.Destroy(instance);
                    _editor.Scene.MarkSceneEdited(Model.Scene);
                }
                var folder = _editor.ContentDatabase.Find(Path.GetDirectoryName(path));
                if (folder != null) _editor.ContentDatabase.RefreshFolder(folder, false);
                Document.MarkSaved(); Editor.Log("Saved texture mask: " + path);
            }
            catch (Exception ex) { Editor.LogError("Texture paint: " + ex.Message); }
        }
        public override void OnSelected()
        {
            base.OnSelected();
            if (_mode == null) { _mode = new TexturePaintingMode(this); _editor.Windows.EditWin.Viewport.Gizmos.AddMode(_mode); }
            _editor.Windows.EditWin.Viewport.Gizmos.ActiveMode = _mode;
            Level.SceneSaving += OnSceneSaving; Level.SceneSaved += OnSceneSaved;
            if (Model && _preview) { Model.SetMaterial(_slot, _preview); _previewVisible = true; }
        }
        public override void OnDeselected()
        {
            _mode?.Gizmo.EndStroke(); Restore();
            Level.SceneSaving -= OnSceneSaving; Level.SceneSaved -= OnSceneSaved;
            base.OnDeselected();
        }
        public override void OnDestroy()
        {
            Restore(); Level.SceneSaving -= OnSceneSaving; Level.SceneSaved -= OnSceneSaved;
            Document?.Dispose(); Meshes.Dispose(); Object.Destroy(_preview);
            base.OnDestroy();
        }
    }
    internal sealed class TexturePaintingMode : EditorGizmoMode
    {
        internal TexturePaintingGizmo Gizmo;
        private readonly TexturePaintingTab _tab;
        internal TexturePaintingMode(TexturePaintingTab tab) { _tab = tab; }
        public override void Init(IGizmoOwner owner) { base.Init(owner); Gizmo = new TexturePaintingGizmo(owner, _tab); }
        public override void OnActivated() { base.OnActivated(); Owner.Gizmos.Active = Gizmo; }
        public override void OnDeactivated() { Gizmo.EndStroke(); base.OnDeactivated(); }
    }
    internal sealed class TexturePaintingGizmo : GizmoBase
    {
        private readonly TexturePaintingTab _tab;
        private byte[] _before;
        private bool _changed, _hit;
        private Vector3 _point;
        private float _elapsed;
        internal TexturePaintingGizmo(IGizmoOwner owner, TexturePaintingTab tab) : base(owner) { _tab = tab; }
        internal void EndStroke()
        {
            if (_before != null && _changed && _tab.Document != null) Editor.Instance.Undo.AddAction(new TexturePaintStroke(_tab.Document, _before));
            _before = null; _changed = false;
        }
        public override void Update(float dt)
        {
            _hit = false;
            if (!IsActive || !_tab.Model || _tab.Document == null || Owner.IsRightMouseButtonDown || Owner.IsAltKeyDown) { EndStroke(); return; }
            var ray = Owner.MouseRay; var view = new Ray(Owner.ViewPosition, Owner.ViewDirection);
            var node = Owner.SceneGraphRoot.RayCast(ref ray, ref view, out var distance, out var normal, SceneGraphNode.RayCastData.FlagTypes.SkipColliders | SceneGraphNode.RayCastData.FlagTypes.SkipEditorPrimitives);
            if (!(node is ActorNode actor) || actor.Actor != _tab.Model) { EndStroke(); return; }
            _hit = true; _point = ray.GetPoint(distance);
            if (!Owner.IsLeftMouseButtonDown) { EndStroke(); return; }
            var meshes = _tab.Meshes.MeshDatas;
            if (meshes == null) return; // Asynchronous mesh cache; never block dragging for readback.
            _elapsed += dt;
            if (_before != null && _elapsed < 1f / 30) return;
            _elapsed = 0;
            if (_before == null) _before = (byte[])_tab.Document.Pixels.Clone();
            var settings = _tab.Options;
            var transform = _tab.Model.Transform;
            var center = Float3.Zero;
            var color = Owner.IsControlDown ? Color.Transparent : settings.Color;
            bool painted = false;
            for (int meshIndex = 0; meshIndex < meshes[0].Length; meshIndex++)
            {
                if (_tab.Model.Model.LODs[0].Meshes[meshIndex].MaterialSlotIndex != _tab.ActiveMaterialSlot) continue;
                var mesh = meshes[0][meshIndex];
                var positions = mesh.VertexAccessor.Position(); var uv = mesh.VertexAccessor.TexCoord(_tab.ActiveUV);
                if (!positions.IsValid || !uv.IsValid) continue;
                var indices = mesh.IndexBuffer;
                for (int i = 0; i + 2 < indices.Length; i += 3)
                {
                    int ia = (int)indices[i], ib = (int)indices[i + 1], ic = (int)indices[i + 2];
                    Float3 a = (Float3)(transform.LocalToWorld(positions.GetFloat3(ia)) - _point);
                    Float3 b = (Float3)(transform.LocalToWorld(positions.GetFloat3(ib)) - _point);
                    Float3 c = (Float3)(transform.LocalToWorld(positions.GetFloat3(ic)) - _point);
                    if (!settings.PaintBackfaces && Float3.Dot(Float3.Cross(b - a, c - a), (Float3)normal) < 0) continue;
                    painted |= _tab.Document.PaintTriangle(a, b, c, uv.GetFloat2(ia), uv.GetFloat2(ib), uv.GetFloat2(ic), center, settings.Radius, color, settings.Strength, settings.Falloff, settings.Channels);
                }
            }
            if (painted) { _changed = true; _tab.Document.Upload(); }
        }
        public override void Draw(ref RenderContext context)
        {
            if (IsActive && _hit) DebugDraw.DrawWireSphere(new BoundingSphere(_point, _tab.Options.Radius), Color.Yellow);
        }
        public override void OnDeactivated() { EndStroke(); base.OnDeactivated(); }
    }
}
