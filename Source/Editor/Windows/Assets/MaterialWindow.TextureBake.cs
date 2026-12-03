// Copyright (c) Wojciech Figat. All rights reserved.
using System;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using FlaxEditor.Surface;
using FlaxEditor.SceneGraph;
using FlaxEngine;
using FlaxEngine.GUI;
using Object = FlaxEngine.Object;
namespace FlaxEditor.Windows.Assets
{
    public sealed partial class MaterialWindow
    {
        private sealed class BakeOwner : IVisjectSurfaceOwner
        {
            public Asset SurfaceAsset => null;
            public string SurfaceName => "Texture bake";
            public byte[] SurfaceData { get; set; }
            public VisjectSurfaceContext ParentContext => null;
            public Undo Undo { get; } = new Undo { Enabled = false };
            public void OnContextCreated(VisjectSurfaceContext context) { }
            public void OnSurfaceEditedChanged() { }
            public void OnSurfaceGraphEdited() { }
            public void OnSurfaceClose() { }
        }
        private Task<PreviewCompilation> _textureBakeCompile;
        private PreviewCompilation _textureBakeLoading;
        private SurfaceNode _textureBakeNode;
        private string _textureBakePath;
        private Texture _textureBakeTarget;
        private Model _textureBakeModel;
        private Transform _textureBakeTransform;
        private int _textureBakeUV, _textureBakeSize;
        internal void BakeTexture(SurfaceNode node)
        {
            if (_textureBakeCompile != null || _textureBakeLoading != null) { Editor.LogWarning("A texture bake is already running."); return; }
            try
            {
                int size = (int)node.Values[1], uv = (int)node.Values[2] - 1;
                if (size < 16 || size > 8192) throw new ArgumentException("Bake resolution must be between 16 and 8192.");
                StaticModel actor = null;
                if (uv >= 0)
                {
                    actor = Editor.SceneEditing.Selection.OfType<ActorNode>().Select(n => n.Actor).OfType<StaticModel>().FirstOrDefault();
                    if (!actor || !actor.Model || !actor.Model.IsLoaded) throw new InvalidOperationException("Select a loaded model to bake into its UVs, or select Flat (no UV).");
                }
                var target = FlaxEngine.Content.LoadAsync<Texture>((Guid)node.Values[0]);
                string path = target?.Path;
                if (string.IsNullOrEmpty(path))
                {
                    if (FileSystem.ShowSaveFileDialog(Editor.Windows.MainWindow, Path.GetDirectoryName(_item.Path), "Texture (*.flax)\0*.flax\0", false, "Save baked RGBA mask", out var paths) || paths == null || paths.Length == 0) return;
                    path = paths[0];
                    if (!path.EndsWith(".flax", StringComparison.OrdinalIgnoreCase)) path += ".flax";
                    if (File.Exists(path)) throw new InvalidOperationException("Choose a new texture path or assign the existing target texture to the baker node.");
                }
                if (_surface.Save()) throw new InvalidOperationException("Cannot capture the material graph.");
                var bakeSurface = BuildTextureBakeGraph(SurfaceData, node.ID);
                FillMaterialInfo(out var info);
                info.Domain = MaterialDomain.Surface;
                info.ShadingModel = MaterialShadingModel.Unlit;
                info.BlendMode = MaterialBlendMode.Opaque;
                info.TessellationMode = TessellationMethod.None;
                info.FeaturesFlags = MaterialFeaturesFlags.DisableShadows;
                _textureBakeNode = node;
                _textureBakePath = path;
                _textureBakeTarget = target;
                _textureBakeUV = uv;
                _textureBakeSize = size;
                _textureBakeModel = actor?.Model;
                _textureBakeTransform = actor?.Transform ?? Transform.Identity;
                var sourcePath = _asset.Path;
                _textureBakeCompile = Task.Run(() => CompilePreview(sourcePath, bakeSurface, info, 0));
            }
            catch (Exception ex) { Editor.LogError("Texture bake: " + ex.Message); }
        }
        private static byte[] BuildTextureBakeGraph(byte[] source, uint nodeId)
        {
            var owner = new BakeOwner { SurfaceData = source };
            var graph = new MaterialSurface(owner, null, owner.Undo);
            try
            {
                if (graph.Load()) throw new InvalidOperationException("Cannot load the bake graph.");
                var bake = graph.Context.FindNode(nodeId);
                bake.SetValue(7, true);
                var root = graph.FindNode(1, 55) ?? graph.FindNode(1, 1);
                if (root != null) { foreach (var b in root.GetBoxes()) b.RemoveConnections(); graph.Nodes.Remove(root); root.Dispose(); }
                root = graph.Context.SpawnNode(1, 1, Float2.Zero);
                bake.GetBox(64).Connect(root.GetBox(3));
                var alpha = bake.GetBox(3);
                if (alpha.HasAnyConnection) alpha.Connections[0].Connect(root.GetBox(9));
                else { var value = graph.Context.SpawnNode(2, 3, Float2.Zero); value.SetValue(0, (float)bake.Values[6]); value.GetBox(0).Connect(root.GetBox(9)); }
                if (graph.Save()) throw new InvalidOperationException("Cannot save bake graph.");
            }
            finally { graph.Dispose(); }
            return owner.SurfaceData;
        }
        private void UpdateTextureBake()
        {
            if (_textureBakeCompile != null && _textureBakeCompile.IsCompleted)
            {
                var result = _textureBakeCompile.GetAwaiter().GetResult();
                _textureBakeCompile = null;
                if (result.Error != null || !result.Material) { Editor.LogError("Texture bake compilation failed: " + result.Error); return; }
                result.Material.Reload();
                _textureBakeLoading = result;
            }
            if (_textureBakeLoading == null || (!_textureBakeLoading.Material.IsLoaded && !_textureBakeLoading.Material.LastLoadFailed)) return;
            var material = _textureBakeLoading.Material;
            _textureBakeLoading = null;
            if (!material.IsLoaded) { Editor.LogError("Texture bake shader failed to compile. See shader errors."); return; }
            var target = _textureBakeTarget;
            var path = _textureBakePath;
            var node = _textureBakeNode;
            var model = _textureBakeModel;
            var transform = _textureBakeTransform;
            int uv = _textureBakeUV, size = _textureBakeSize;
            bool ownsTarget = !target;
            var task = Object.New<RenderTask>();
            task.Order = 100;
            task.Render += (renderTask, gpu) =>
            {
                renderTask.Enabled = false;
                GPUTexture output = null;
                try
                {
                    output = GPUDevice.Instance.CreateTexture("Material texture bake");
                    var desc = GPUTextureDescription.New2D(size, size, PixelFormat.R8G8B8A8_UNorm);
                    if (output.Init(ref desc) || TextureTools.Bake(gpu, output, material, model, ref transform, uv)) throw new InvalidOperationException("Cannot render bake. Verify the selected mesh UVs and shader support.");
                    if (TextureTools.ReadBakeRGBA(gpu, output, out var pixels)) throw new InvalidOperationException("Cannot read baked texture.");
                    if (!target) target = FlaxEngine.Content.CreateVirtualAsset<Texture>();
                    if (TextureTools.SaveRGBA(target, path, size, size, pixels)) throw new IOException("Cannot save baked mask.");
                    FlaxEngine.Scripting.InvokeOnUpdate(() => { if (!node.IsDisposing) node.SetValue(0, FlaxEngine.Content.LoadAsync<Texture>(path).ID); var folder = Editor.ContentDatabase.Find(Path.GetDirectoryName(path)); if (folder != null) Editor.ContentDatabase.RefreshFolder(folder, false); Editor.Log("Baked RGBA texture: " + path); });
                }
                catch (Exception ex) { FlaxEngine.Scripting.InvokeOnUpdate(() => Editor.LogError("Texture bake: " + ex.Message)); }
                finally { if (ownsTarget) Object.Destroy(target); Object.Destroy(output); Object.Destroy(renderTask); }
            };
        }
    }
}
