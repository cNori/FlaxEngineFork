// Copyright (c) Wojciech Figat. All rights reserved.

using System;
using System.Threading.Tasks;
using System.Collections.Generic;
using System.ComponentModel;
using FlaxEditor.Content;
using FlaxEditor.Scripting;
using FlaxEditor.Surface;
using FlaxEditor.Viewport.Previews;
using FlaxEngine;
using FlaxEngine.Windows.Search;

// ReSharper disable UnusedMember.Local
// ReSharper disable UnusedMember.Global
// ReSharper disable MemberCanBePrivate.Local

namespace FlaxEditor.Windows.Assets
{
    /// <summary>
    /// Material window allows to view and edit <see cref="Material"/> asset.
    /// </summary>
    /// <seealso cref="Material" />
    /// <seealso cref="MaterialSurface" />
    /// <seealso cref="MaterialPreview" />
    public sealed partial class MaterialWindow : VisjectSurfaceWindow<Material, MaterialSurface, MaterialPreview>, ISearchWindow
    {
        private readonly ScriptType[] _newParameterTypes =
        {
            new ScriptType(typeof(float)),
            new ScriptType(typeof(Texture)),
            new ScriptType(typeof(NormalMap)),
            new ScriptType(typeof(CubeTexture)),
            new ScriptType(typeof(GPUTexture)),
            new ScriptType(typeof(GPUBuffer)),
            new ScriptType(typeof(ChannelMask)),
            new ScriptType(typeof(bool)),
            new ScriptType(typeof(int)),
            new ScriptType(typeof(Float2)),
            new ScriptType(typeof(Float3)),
            new ScriptType(typeof(Float4)),
            new ScriptType(typeof(Vector2)),
            new ScriptType(typeof(Vector3)),
            new ScriptType(typeof(Vector4)),
            new ScriptType(typeof(Color)),
            new ScriptType(typeof(Matrix)),
        };

        /// <summary>
        /// The material properties proxy object.
        /// </summary>
        private sealed class PropertiesProxy
        {
            // EEVEE 4.2 surface settings. Tessellation remains in its existing section.
            [EditorOrder(0), EditorDisplay("Settings", "Backface Culling: Camera"), VisibleIf(nameof(IsStandard)), DefaultValue(true), Tooltip("Hide back-facing polygons in camera rendering. Does not change shadow culling.")]
            public bool BackfaceCulling
            {
                get => CullMode != CullMode.TwoSided;
                set => CullMode = value ? CullMode.Normal : CullMode.TwoSided;
            }

            [EditorOrder(1), EditorDisplay("Settings", "Backface Culling: Shadow"), VisibleIf(nameof(IsStandard)), DefaultValue(false), Tooltip("Hide back-facing polygons in shadow maps independently of camera visibility.")]
            public bool ShadowBackfaceCulling;

            [EditorOrder(2), EditorDisplay("Settings"), VisibleIf(nameof(CanChooseRenderMethod)), DefaultValue(MaterialRenderMethod.Dithered), Tooltip("Dithered approximates transparency without sorting and may show noise. Blended uses smooth alpha blending and may show sorting artifacts. Use a comparison node before Alpha for hard cutouts.")]
            public MaterialRenderMethod RenderMethod
            {
                get => _renderMethod;
                set { _renderMethod = value; _preserveLegacyBlend = false; }
            }
            private MaterialRenderMethod _renderMethod;
            private bool _preserveLegacyBlend;

            [EditorOrder(3), EditorDisplay("Settings"), VisibleIf(nameof(IsStandard)), DefaultValue(true), Tooltip("Use the shader's alpha when casting shadows. Disable for a solid shadow silhouette. Object shadow visibility controls whether it casts shadows at all.")]
            public bool TransparentShadows = true;

            [EditorOrder(900), EditorDisplay("Advanced", "Show Advanced Settings"), NoSerialize, Tooltip("Show legacy and specialized Flax rendering options without changing their stored values.")]
            public bool ShowAdvanced;

            // General

            [HideInEditor]
            public MaterialDomain Domain;

            [HideInEditor]
            public MaterialShadingModel ShadingModel;

            [HideInEditor]
            public MaterialBlendMode BlendMode;

            // Rendering

            [HideInEditor]
            public CullMode CullMode;

            [VisibleIf(nameof(ShowAdvanced)), EditorOrder(110), DefaultValue(false), VisibleIf(nameof(IsStandardOrGUI)), EditorDisplay("Advanced"), Tooltip("If checked, geometry will be rendered in wireframe mode without solid triangles fill.")]
            public bool Wireframe;

            [VisibleIf(nameof(ShowAdvanced)), EditorOrder(120), DefaultValue(true), VisibleIf(nameof(IsStandard)), EditorDisplay("Advanced"), Tooltip("Enables performing depth test during material rendering.")]
            public bool DepthTest;

            [VisibleIf(nameof(ShowAdvanced)), EditorOrder(130), DefaultValue(true), VisibleIf(nameof(IsStandard)), EditorDisplay("Advanced"), Tooltip("Enable writing to the depth buffer during material rendering.")]
            public bool DepthWrite;

            // Transparency

            [VisibleIf(nameof(ShowAdvanced)), EditorOrder(200), DefaultValue(MaterialTransparentLightingMode.Surface), VisibleIf(nameof(IsForward)), EditorDisplay("Advanced"), Tooltip("Transparent material lighting mode.")]
            public MaterialTransparentLightingMode TransparentLightingMode;

            [VisibleIf(nameof(ShowAdvanced)), EditorOrder(205), DefaultValue(true), VisibleIf(nameof(IsForward)), EditorDisplay("Advanced"), Tooltip("Enables reflections when rendering material.")]
            public bool EnableReflections;

            [VisibleIf(nameof(EnableReflections))]
            [VisibleIf(nameof(ShowAdvanced)), EditorOrder(210), DefaultValue(false), VisibleIf(nameof(IsForward)), EditorDisplay("Advanced"), Tooltip("Enables Screen Space Reflections when rendering material.")]
            public bool EnableScreenSpaceReflections;

            [VisibleIf(nameof(ShowAdvanced)), EditorOrder(210), DefaultValue(true), VisibleIf(nameof(IsForward)), EditorDisplay("Advanced"), Tooltip("Enables fog effects when rendering material.")]
            public bool EnableFog;

            [VisibleIf(nameof(ShowAdvanced)), EditorOrder(220), DefaultValue(true), VisibleIf(nameof(IsForward)), EditorDisplay("Advanced"), Tooltip("Enables distortion effect when rendering.")]
            public bool EnableDistortion;

            [VisibleIf(nameof(ShowAdvanced)), EditorOrder(221), DefaultValue(true), VisibleIf(nameof(IsForward)), EditorDisplay("Advanced"), Tooltip("Enables shadows sampling for lights when rendering material.")]
            public bool EnableShadows;

            [VisibleIf(nameof(ShowAdvanced)), EditorOrder(224), DefaultValue(false), VisibleIf(nameof(IsForward)), EditorDisplay("Advanced"), Tooltip("Enables sampling Global Illumination in material (eg. light probes or volumetric lightmap).")]
            public bool EnableGlobalIllumination;

            [VisibleIf(nameof(ShowAdvanced)), EditorOrder(225), DefaultValue(false), VisibleIf(nameof(IsForward)), EditorDisplay("Advanced"), Tooltip("Enables refraction offset based on the difference between the per-pixel normal and the per-vertex normal. Useful for large water-like surfaces.")]
            public bool PixelNormalOffsetRefraction;

            [VisibleIf(nameof(ShowAdvanced)), EditorOrder(230), DefaultValue(0.12f), VisibleIf(nameof(IsForward)), EditorDisplay("Advanced", "Legacy Opacity Threshold"), Tooltip("Cutoff used by legacy transparent depth rendering. EEVEE transparent shadows use material alpha directly."), Limit(0.0f, 1.0f, 0.01f)]
            public float OpacityThreshold;

            // Tessellation

            [EditorOrder(300), DefaultValue(TessellationMethod.None), VisibleIf(nameof(IsStandard)), EditorDisplay("Tessellation"), Tooltip("Mesh tessellation method.")]
            public TessellationMethod TessellationMode;

            [EditorOrder(310), DefaultValue(15), VisibleIf(nameof(IsStandard)), EditorDisplay("Tessellation"), Tooltip("Maximum triangle tessellation factor."), Limit(1, 60, 0.01f)]
            public int MaxTessellationFactor;

            // Misc

            [VisibleIf(nameof(ShowAdvanced)), EditorOrder(400), DefaultValue(false), VisibleIf(nameof(IsStandard)), EditorDisplay("Advanced"), Tooltip("If checked, material input normal will be assumed as world-space rather than tangent-space.")]
            public bool InputWorldSpaceNormal;

            [VisibleIf(nameof(ShowAdvanced)), EditorOrder(410), DefaultValue(false), VisibleIf(nameof(IsStandard)), EditorDisplay("Advanced", "Dithered LOD Transition"), Tooltip("If checked, material uses dithered model LOD transition for smoother LODs switching.")]
            public bool DitheredLODTransition;

            [VisibleIf(nameof(ShowAdvanced)), EditorOrder(420), DefaultValue(0.3f), VisibleIf(nameof(IsStandard)), EditorDisplay("Advanced", "Legacy Mask Threshold"), Tooltip("Cutoff for legacy material masking. For the EEVEE render methods, build cutouts with a comparison node before Alpha."), Limit(0.0f, 1.0f, 0.01f)]
            public float MaskThreshold;

            [VisibleIf(nameof(ShowAdvanced)), EditorOrder(430), DefaultValue(MaterialDecalBlendingMode.Translucent), VisibleIf(nameof(IsDecal)), EditorDisplay("Advanced"), Tooltip("The decal material blending mode.")]
            public MaterialDecalBlendingMode DecalBlendingMode;

            [VisibleIf(nameof(ShowAdvanced)), EditorOrder(440), DefaultValue(MaterialPostFxLocation.AfterPostProcessingPass), VisibleIf(nameof(IsPostProcess)), EditorDisplay("Advanced"), Tooltip("The post fx material rendering location.")]
            public MaterialPostFxLocation PostFxLocation;

            // Parameters

            [EditorOrder(1000), EditorDisplay("Parameters"), CustomEditor(typeof(ParametersEditor)), NoSerialize]
            // ReSharper disable once UnusedAutoPropertyAccessor.Local
            public MaterialWindow Window { get; set; }

            [HideInEditor, Serialize]
            // ReSharper disable once UnusedMember.Local
            public List<SurfaceParameter> Parameters
            {
                get => Window.Surface.Parameters;
                set => throw new Exception("No setter.");
            }

            // Visibility conditionals

            private bool CanChooseRenderMethod => Domain == MaterialDomain.Surface || Domain == MaterialDomain.Particle || Domain == MaterialDomain.Deformable;

            private bool IsPostProcess => Domain == MaterialDomain.PostProcess;
            private bool IsDecal => Domain == MaterialDomain.Decal;
            private bool IsGUI => Domain == MaterialDomain.GUI;
            private bool IsStandard => Domain == MaterialDomain.Surface || Domain == MaterialDomain.Terrain || Domain == MaterialDomain.Particle || Domain == MaterialDomain.Deformable;
            private bool IsForward => Domain == MaterialDomain.Particle || ((Domain == MaterialDomain.Deformable || Domain == MaterialDomain.Surface) && RenderMethod == MaterialRenderMethod.Blended);
            private bool IsStandardOrGUI => IsStandard || IsGUI;

            /// <summary>
            /// Gathers parameters from the specified material.
            /// </summary>
            /// <param name="window">The window.</param>
            public void OnLoad(MaterialWindow window)
            {
                // Update cache
                var material = window.Asset;
                var info = material.Info;
                Wireframe = (info.FeaturesFlags & MaterialFeaturesFlags.Wireframe) != 0;
                CullMode = info.CullMode;
                ShadowBackfaceCulling = (info.FeaturesFlags & MaterialFeaturesFlags.ShadowBackfaceCulling) != 0;
                RenderMethod = info.BlendMode == MaterialBlendMode.Opaque ? MaterialRenderMethod.Dithered : MaterialRenderMethod.Blended;
                TransparentShadows = (info.FeaturesFlags & MaterialFeaturesFlags.OpaqueShadows) == 0;
                DepthTest = (info.FeaturesFlags & MaterialFeaturesFlags.DisableDepthTest) == 0;
                DepthWrite = (info.FeaturesFlags & MaterialFeaturesFlags.DisableDepthWrite) == 0;
                EnableReflections = (info.FeaturesFlags & MaterialFeaturesFlags.DisableReflections) == 0;
                EnableScreenSpaceReflections = (info.FeaturesFlags & MaterialFeaturesFlags.ScreenSpaceReflections) != 0;
                EnableFog = (info.FeaturesFlags & MaterialFeaturesFlags.DisableFog) == 0;
                EnableDistortion = (info.FeaturesFlags & MaterialFeaturesFlags.DisableDistortion) == 0;
                EnableShadows = (info.FeaturesFlags & MaterialFeaturesFlags.DisableShadows) == 0;
                EnableGlobalIllumination = (info.FeaturesFlags & MaterialFeaturesFlags.GlobalIllumination) != 0;
                PixelNormalOffsetRefraction = (info.FeaturesFlags & MaterialFeaturesFlags.PixelNormalOffsetRefraction) != 0;
                InputWorldSpaceNormal = (info.FeaturesFlags & MaterialFeaturesFlags.InputWorldSpaceNormal) != 0;
                DitheredLODTransition = (info.FeaturesFlags & MaterialFeaturesFlags.DitheredLODTransition) != 0;
                OpacityThreshold = info.OpacityThreshold;
                TessellationMode = info.TessellationMode;
                MaxTessellationFactor = info.MaxTessellationFactor;
                MaskThreshold = info.MaskThreshold;
                DecalBlendingMode = info.DecalBlendingMode;
                TransparentLightingMode = info.TransparentLightingMode;
                PostFxLocation = info.PostFxLocation;
                BlendMode = info.BlendMode;
                _preserveLegacyBlend = BlendMode == MaterialBlendMode.Additive || BlendMode == MaterialBlendMode.Multiply;
                ShadingModel = info.ShadingModel;
                Domain = info.Domain;

                // Link
                Window = window;
            }

            /// <summary>
            /// Saves the material properties to the material info structure.
            /// </summary>
            /// <param name="info">The material info.</param>
            public void OnSave(ref MaterialInfo info)
            {
                // Update flags
                info.CullMode = CullMode;
                if (Wireframe)
                    info.FeaturesFlags |= MaterialFeaturesFlags.Wireframe;
                if (!DepthTest)
                    info.FeaturesFlags |= MaterialFeaturesFlags.DisableDepthTest;
                if (!DepthWrite)
                    info.FeaturesFlags |= MaterialFeaturesFlags.DisableDepthWrite;
                if (!EnableReflections)
                    info.FeaturesFlags |= MaterialFeaturesFlags.DisableReflections;
                if (EnableScreenSpaceReflections)
                    info.FeaturesFlags |= MaterialFeaturesFlags.ScreenSpaceReflections;
                if (!EnableFog)
                    info.FeaturesFlags |= MaterialFeaturesFlags.DisableFog;
                if (!EnableDistortion)
                    info.FeaturesFlags |= MaterialFeaturesFlags.DisableDistortion;
                if (!EnableShadows)
                    info.FeaturesFlags |= MaterialFeaturesFlags.DisableShadows;
                if (EnableGlobalIllumination)
                    info.FeaturesFlags |= MaterialFeaturesFlags.GlobalIllumination;
                if (PixelNormalOffsetRefraction)
                    info.FeaturesFlags |= MaterialFeaturesFlags.PixelNormalOffsetRefraction;
                if (InputWorldSpaceNormal)
                    info.FeaturesFlags |= MaterialFeaturesFlags.InputWorldSpaceNormal;
                if (DitheredLODTransition)
                    info.FeaturesFlags |= MaterialFeaturesFlags.DitheredLODTransition;
                info.OpacityThreshold = OpacityThreshold;
                info.TessellationMode = TessellationMode;
                info.MaxTessellationFactor = MaxTessellationFactor;
                info.MaskThreshold = MaskThreshold;
                info.DecalBlendingMode = DecalBlendingMode;
                info.TransparentLightingMode = TransparentLightingMode;
                info.PostFxLocation = PostFxLocation;
                info.BlendMode = BlendMode;
                info.ShadingModel = ShadingModel;
                info.Domain = Domain;
                if (IsStandard)
                {
                    // These are material-wide rasterization decisions, not BSDF-node options.
                    info.FeaturesFlags |= MaterialFeaturesFlags.MaterialSettings;
                    if (RenderMethod == MaterialRenderMethod.Dithered)
                    {
                        info.BlendMode = MaterialBlendMode.Opaque;
                        info.FeaturesFlags |= MaterialFeaturesFlags.DitheredTransparency;
                    }
                    else info.BlendMode = _preserveLegacyBlend ? BlendMode : MaterialBlendMode.Transparent;
                    if (!TransparentShadows) info.FeaturesFlags |= MaterialFeaturesFlags.OpaqueShadows;
                    if (ShadowBackfaceCulling) info.FeaturesFlags |= MaterialFeaturesFlags.ShadowBackfaceCulling;
                }
            }

            /// <summary>
            /// Clears temporary data.
            /// </summary>
            public void OnClean()
            {
                // Unlink
                Window = null;
            }
        }

        private readonly PropertiesProxy _properties;

        private sealed class PreviewCompilation
        {
            public int Revision;
            public Material Material;
            public Exception Error;
        }

        private Task<PreviewCompilation> _previewCompilation;
        private PreviewCompilation _loadingPreview;
        private byte[] _surfaceSnapshot;
        private byte[] _previewSurfaceSnapshot;
        private readonly MaterialPreviewParameters _previewParameters = new MaterialPreviewParameters();
        private MaterialInfo _snapshotInfo;
        private DateTime _compileAfter;
        private int _surfaceRevision;
        private int _requestedRevision;
        private int _previewRevision;
        private bool _unlinked;

        private static PreviewCompilation CompilePreview(string sourcePath, byte[] surface, MaterialInfo info, int revision)
        {
            var result = new PreviewCompilation { Revision = revision };
            try
            {
                // Compile a separate asset: the visible material and its GPU shader
                // stay valid until the replacement has finished loading successfully.
                if (Editor.Instance.ContentEditing.FastTempAssetClone(sourcePath, out var path))
                    throw new InvalidOperationException("Cannot clone material preview.");
                var material = FlaxEngine.Content.LoadAsync<Material>(path);
                if (!material || (material.WaitForLoaded() && !material.LastLoadFailed) || material.SaveSurface(surface, info))
                    throw new InvalidOperationException("Cannot prepare material preview.");
                result.Material = material;
            }
            catch (Exception ex)
            {
                result.Error = ex;
            }
            return result;
        }

        /// <inheritdoc />
        public override void Update(float deltaTime)
        {
            base.Update(deltaTime);
            if (_unlinked)
                return;
            UpdateNodePreviews();
            if (_previewCompilation != null && _previewCompilation.IsCompleted)
            {
                var result = _previewCompilation.Result;
                _previewCompilation = null;
                if (result.Revision == _surfaceRevision)
                {
                    if (result.Material)
                    {
                        // Reload must be initiated on the main thread: Asset.Reload
                        // called from a worker only schedules a future main-thread
                        // action, so WaitForLoaded there could observe the old shader.
                        // The actual source generation/compilation uses the content
                        // loader; poll its completion without waiting here.
                        result.Material.Reload();
                        _loadingPreview = result;
                    }
                    else
                    {
                        Editor.LogError(result.Error?.ToString());
                    }
                }
            }
            if (_loadingPreview != null && (_loadingPreview.Material.IsLoaded || _loadingPreview.Material.LastLoadFailed))
            {
                var result = _loadingPreview;
                _loadingPreview = null;
                // A slow result must never replace a more recent edit (including undo).
                if (result.Revision == _surfaceRevision)
                {
                    if (result.Material.IsLoaded)
                    {
                        _asset = result.Material;
                        // Parameter tweaks do not trigger graph recompilation. Keep any
                        // values edited while this snapshot was compiling.
                        foreach (var parameter in _asset.Parameters)
                        {
                            foreach (var source in _surface.Parameters)
                            {
                                if (parameter.ParameterID != source.ID)
                                    continue;
                                parameter.Value = source.Value;
                                break;
                            }
                        }
                        _previewParameters.Apply(_asset);
                        _preview.Material = _asset;
                        _previewRevision = result.Revision;
                    }
                    else
                    {
                        Editor.LogError("Cannot compile material preview. See shader errors in the log.");
                    }
                }
            }
            if (_previewCompilation == null && _loadingPreview == null && _surfaceSnapshot != null &&
                _requestedRevision != _surfaceRevision && DateTime.UtcNow >= _compileAfter)
            {
                var path = _asset.Path;
                var surface = _previewSurfaceSnapshot ?? _surfaceSnapshot;
                var info = _snapshotInfo;
                var revision = _surfaceRevision;
                _requestedRevision = revision;
                _previewCompilation = Task.Run(() => CompilePreview(path, surface, info, revision));
            }
        }

        /// <inheritdoc />
        public MaterialWindow(Editor editor, AssetItem item)
        : base(editor, item)
        {
            // Asset preview
            _preview = new MaterialPreview(true)
            {
                Parent = _split2.Panel1
            };

            // Asset properties proxy
            _properties = new PropertiesProxy();

            // Surface
            _surface = new MaterialSurface(this, Save, _undo)
            {
                Parent = _split1.Panel1,
                Enabled = false
            };

            // Toolstrip
            SurfaceUtils.PerformCommonSetup(this, _toolstrip, _surface, out _saveButton, out _undoButton, out _redoButton);
            _toolstrip.AddButton(editor.Icons.Generic_Code, ShowSourceCode).LinkTooltip("Show generated shader source code");
            _toolstrip.AddSeparator();
            _toolstrip.AddButton(editor.Icons.Generic_Docs, () => Platform.OpenUrl(Utilities.Constants.DocsUrl + "manual/graphics/materials/index.html")).LinkTooltip("See documentation to learn more");
        }

        private void ShowSourceCode()
        {
            var source = Editor.GetShaderSourceCode(_asset);
            Utilities.Utils.ShowSourceCodeWindow(source, "Material Source", RootWindow.Window);
        }

        /// <summary>
        /// Gets material info from UI.
        /// </summary>
        /// <param name="info">Output info.</param>
        public void FillMaterialInfo(out MaterialInfo info)
        {
            info = MaterialInfo.CreateDefault();
            _properties.OnSave(ref info);
        }

        /// <summary>
        /// Gets or sets the main material node.
        /// </summary>
        internal Surface.Archetypes.Material.SurfaceNodeMaterial MainNode
        {
            get
            {
                var mainNode = (_surface.FindNode(1, 55) ?? _surface.FindNode(1, 1)) as Surface.Archetypes.Material.SurfaceNodeMaterial;
                if (mainNode == null)
                {
                    Editor.LogError("Failed to find main material node.");
                }
                return mainNode;
            }
        }

        /// <inheritdoc />
        public override IEnumerable<ScriptType> NewParameterTypes => _newParameterTypes;

        /// <inheritdoc />
        public override void SetParameter(int index, object value)
        {
            try
            {
                Asset.Parameters[index].Value = value;
            }
            catch
            {
                // Ignored
            }

            base.SetParameter(index, value);
        }

        /// <inheritdoc />
        protected override void OnPropertyEdited()
        {
            base.OnPropertyEdited();

            // Refresh main node
            var mainNode = MainNode;
            mainNode?.UpdateBoxes();
        }

        /// <inheritdoc />
        protected override void UnlinkItem()
        {
            _unlinked = true;
            ClearNodePreviews();
            _surfaceRevision++;
            _surfaceSnapshot = null;
            // The worker owns its temporary asset and never calls into this window.
            // Closing, discarding or scripts reload must not wait on compilation.
            _previewCompilation = null;
            _loadingPreview = null;
            _properties.OnClean();
            _preview.Material = null;

            base.UnlinkItem();
        }

        /// <inheritdoc />
        protected override void OnAssetLinked()
        {
            _unlinked = false;
            _preview.Material = _asset;

            base.OnAssetLinked();
        }

        /// <inheritdoc />
        public override string SurfaceName => "Material";

        /// <inheritdoc />
        public override byte[] SurfaceData
        {
            get => _surfaceSnapshot ?? _asset.LoadSurface(true);
            set
            {
                // Only graph serialization and UI settings capture run on the UI thread.
                // Rapid edits replace this snapshot instead of queuing every intermediate shader.
                FillMaterialInfo(out var info);
                _surfaceSnapshot = (byte[])value.Clone();
                if (_previewSurfaceSnapshot != null && info.Equals(_snapshotInfo) && _previewParameters.TryUpdateValues(_surface))
                {
                    _previewParameters.Apply(_asset);
                    RefreshNodePreviews();
                    return;
                }
                var preview = _previewParameters.Build(_surfaceSnapshot);
                var changed = !info.Equals(_snapshotInfo) || _previewSurfaceSnapshot == null ||
                              !System.Linq.Enumerable.SequenceEqual(preview, _previewSurfaceSnapshot);
                _snapshotInfo = info;
                _previewSurfaceSnapshot = preview;
                _previewParameters.Apply(_asset);
                RefreshNodePreviews();
                if (changed)
                {
                    _surfaceRevision++;
                    _compileAfter = DateTime.UtcNow.AddMilliseconds(150);
                }
            }
        }

        /// <inheritdoc />
        protected override bool LoadSurface()
        {
            // Explicit reload/reimport replaces the editing state; a pending old
            // preview must not overwrite it when its worker eventually finishes.
            _surfaceSnapshot = null;
            _previewSurfaceSnapshot = null;
            _previewParameters.Values.Clear();
            _surfaceRevision++;
            _requestedRevision = _previewRevision = _surfaceRevision;
            // Init material properties and parameters proxy
            _properties.OnLoad(this);

            // Load surface graph
            if (_surface.Load())
            {
                Editor.LogError("Failed to load material surface.");
                return true;
            }

            return false;
        }

        /// <inheritdoc />
        protected override bool SaveSurface()
        {
            return _surface.Save();
        }

        /// <inheritdoc />
        protected override void OnSurfaceEditingStart()
        {
            _propertiesEditor.Select(_properties);

            base.OnSurfaceEditingStart();
            // Prepare uniforms once on opening, before the first slider edit.
            _surface.Save();
        }

        /// <inheritdoc />
        protected override bool CanEditSurfaceOnAssetLoadError => true;

        /// <inheritdoc />
        protected override bool SaveToOriginal()
        {
            // Saving persists the newest graph, even while an older preview is compiling.
            // Do not copy a stale temporary file or wait for its shader compilation.
            FillMaterialInfo(out var info);
            var original = FlaxEngine.Content.LoadAsync<Material>(_item.ID);
            if (!original || original.SaveSurface(_surfaceSnapshot ?? SurfaceData, info))
            {
                Editor.LogError("Failed to save material surface data.");
                return true;
            }
            if (_previewParameters.Values.Count == 0 && _previewRevision == _surfaceRevision)
            {
                Guid dstId = _item.ID;
                Guid srcId = _asset.ID;
                Editor.Internal_CopyCache(ref dstId, ref srcId);
            }
            original.Reload();
            return false;
        }

        /// <inheritdoc />
        public SearchAssetTypes AssetType => SearchAssetTypes.Material;
    }
}
