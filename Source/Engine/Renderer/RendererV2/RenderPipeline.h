// Copyright (c) Wojciech Figat. All rights reserved.

#pragma once

#include "Engine/Scripting/ScriptingObject.h"
#include "Engine/Core/Collections/Dictionary.h"
#include "Engine/Core/Log.h"
#include "Engine/Platform/Base/PlatformBase.h"
#include "Engine/Graphics/GPUResource.h"
#include "Engine/Scripting/ScriptingObjectReference.h"
#include "RenderPipelineCompositor.h"
#include "Stages/RenderPipelineStage.h"
#include "Engine/Graphics/Materials/MaterialInfo.h"
#include "Engine/Content/Assets/MaterialBase.h"
#include "Proxys/IRenderPipelineDataProxy.h"
#include "Engine/Core/Types/BaseTypes.h"
#include "Engine/Core/Types/String.h"

/// <summary>Maximum tile resolution for automatic local-light shadows.</summary>
API_ENUM() enum class DynamicShadowResolution
{
    Size32 = 32, Size64 = 64, Size128 = 128, Size256 = 256, Size512 = 512,
    Size1024 = 1024, Size2048 = 2048, Size4096 = 4096, Size8192 = 8192, Size16384 = 16384,
};

/// <summary>Shading models implemented by a render pipeline. Unknown/future models are unsupported until explicitly added.</summary>
API_ENUM(Attributes="Flags") enum class RenderPipelineShadingModels : uint32
{
    None = 0,
    Unlit = 1 << 0,
    Lit = 1 << 1,
    Subsurface = 1 << 2,
    Foliage = 1 << 3,
    CustomLit = 1 << 5,
    Default = Unlit | Lit | Subsurface | Foliage | CustomLit,
};
DECLARE_ENUM_OPERATORS(RenderPipelineShadingModels);

/// <summary>Pipeline availability override for a material Input node, socket or property.</summary>
API_STRUCT() struct FLAXENGINE_API RenderPipelineMaterialInputSupport : ISerializable
{
    DECLARE_SCRIPTING_TYPE_STRUCTURE(RenderPipelineMaterialInputSupport);
    API_AUTO_SERIALIZATION();
    /// <summary>Stable material Input node type ID.</summary>
    API_FIELD() int32 NodeType = 0;
    /// <summary>0: whole node, 1: socket, 2: node property.</summary>
    API_FIELD() int32 ElementKind = 0;
    /// <summary>Socket ID or stored property index; ignored for whole-node rules.</summary>
    API_FIELD() int32 ElementIndex = -1;
    /// <summary>Whether the pipeline provides this input. Its compiler binding must also exist.</summary>
    API_FIELD() bool Supported = false;
    /// <summary>Explanation shown in the material editor and compiler diagnostics.</summary>
    API_FIELD() String Reason;
};

class GPUContext;
class GPUPipelineState;
class SceneRenderTask;
class RenderBuffers;
struct RenderPipelineWorldResources;
struct RenderPipelineViewSettings;
struct RenderPipelineShadowData;
struct RenderPipelineLightVisibility;
struct RenderPipelineGeometryVisibility;
class RenderPipelineStage;


API_ENUM() enum RenderPipelineInitializationStatus
{    
    /// <summary>
    /// The uninitialized init was not called
    /// </summary>
    Uninitialized,

    /// <summary>
    /// The ready
    /// </summary>
    Ready,

    /// <summary>
    /// The loading pipeline is loading shader's,constructing resources
    /// </summary>
    Loading,

    /// <summary>
    /// Something went horribly wrong, it will force engine to close
    /// </summary>
    Failed
};

/// <summary>
/// A runtime pipeline instance with independent state per view.
/// </summary>
API_CLASS(Attributes="ContentContextMenu(\"New/Rendering/Render Pipeline\")") class FLAXENGINE_API RenderPipeline : public ScriptingObject, public ISerializable
{
    DECLARE_SCRIPTING_TYPE(RenderPipeline);
    API_AUTO_SERIALIZATION();
private:
    String NameTag;
    GPUPipelineState* DepthPreviewPS = nullptr;
    GPUPipelineState* ColorOutputPS = nullptr;
    Dictionary<uint64, IRenderPipelineDataProxy*> RenderPipelineDataProxys;
    Array<uint64> FreeProxyIDs;
    uint32 NextProxySlot = 1;
    bool DisposingProxies = false;

    Dictionary<String, ScriptingObjectReference<GPUResource>> SharedResources;
    RenderPipelineInitializationStatus InitializationStatus = Uninitialized;
    bool GraphsDirty = true;
    int32 SelectedCompositorIndex = 0;
    bool Executing = false;
    int32 OverrideCompositorIndex = -1;
    bool AbortRequested = false;
    bool CompileCompositors();
    bool CompileCompositor(int32 index);
    void ReleaseCompositor(RenderPipelineCompositor& compositor);
    bool IsOutputAvailable(const RenderPipelineStage* stage) const;
    bool IsStageActive(const RenderPipelineCompositor::StageState& state) const;
    const RenderPipelineCompositorParameter* FindCompositorParameter(const String& compositorName,const String& name) const;
protected:
    /// <summary>Determines whether this pipeline can use the submitted proxy type.</summary>
    virtual bool SupportsProxy(const IRenderPipelineDataProxy& proxy) const;

    /// <summary>Returns a borrowed proxy for a live registration.</summary>
    IRenderPipelineDataProxy* FindProxy(uint64 proxyID) const;

public:
    /// <summary>Runtime viewpoint selected by the compositor before per-view stages execute.</summary>
    int32 ActiveViewpointIndex = 0;

    /// <summary>HD tile size for Auto point/spot lights. Read every render, so gameplay may change it at runtime. Explicit per-light resolutions remain fixed.</summary>
    API_FIELD() DynamicShadowResolution DynamicShadowHDResolution = DynamicShadowResolution::Size1024;

    /// <summary>Shading models accepted by geometry submission on this pipeline. Unaccepted models are omitted before batching and drawing.</summary>
    API_FIELD() RenderPipelineShadingModels SupportedShadingModels = RenderPipelineShadingModels::Default;
    /// <summary>Checks the material model contract without submitting a draw.</summary>
    API_FUNCTION() bool SupportsShadingModel(MaterialShadingModel model) const;
    /// <summary>Input availability declared by this pipeline. Specific element rules override whole-node rules.</summary>
    API_FIELD() Array<RenderPipelineMaterialInputSupport> MaterialInputSupport;
    /// <summary>Names for the three opaque material AOV attachments. Empty uses AOV0, AOV1, AOV2. Changing names requires material recompilation.</summary>
    API_FIELD() Array<String> MaterialAOVs;
    /// <summary>Timeline frames per second for material Scene Time. Frame equals scaled seconds times this rate, starting at zero; independent of rendering FPS.</summary>
    API_FIELD(Attributes="EditorDisplay(\"Materials\"), Limit(0.001f, 1000.0f)") float SceneFrameRate = 60.0f;
    /// <summary>Global environment material with World Output selected. Its Volume is evaluated throughout the view by VolumetricStage.</summary>
    API_FIELD(Attributes="EditorDisplay(\"World\")") AssetReference<MaterialBase> WorldMaterial;
    /// <summary>Allocation-free signature used by editors to detect capability edits.</summary>
    API_FUNCTION() uint32 GetMaterialInputSupportVersion() const;
    /// <summary>Returns an empty string when supported, otherwise a pipeline-specific explanation.</summary>
    API_FUNCTION() String GetMaterialInputSupportReason(int32 nodeType, int32 elementKind, int32 elementIndex = -1) const;
    /// <summary>Default implementation contract, also used without an active pipeline.</summary>
    API_FUNCTION() static String GetDefaultMaterialInputSupportReason(int32 nodeType, int32 elementKind, int32 elementIndex = -1);



    /// <summary>Borrowed destination task during Execute. Null permits off-screen execution.</summary>
    SceneRenderTask* ActiveRenderTask = nullptr;

    /// <summary>Latest non-blocking SSR miss count and total trace pixels for the view; negative values mean pending.</summary>
    API_FUNCTION() Float2 GetScreenReflectionCoverage(SceneRenderTask* task) const;

    /// <summary>Compositor used for auxiliary reflection-probe views, independent of the active debug compositor.</summary>
    API_FIELD() String ProbeCaptureCompositor = TEXT("Game");
    /// <summary>Executes an auxiliary view through a named compositor without changing the active compositor.</summary>
    bool ExecuteCompositor(SceneRenderTask* task, const String& name);

    /// <summary>Automatic destination compositor for game views, including reflection-probe capture.</summary>
    API_FIELD(Attributes="HideInEditor") String GameCompositor = TEXT("Game");
    /// <summary>Automatic destination compositor for editor viewports.</summary>
    API_FIELD(Attributes="HideInEditor") String EditorCompositor = TEXT("Editor");

    /// <summary>Gets typed parameter declarations, including labels, groups, controls and defaults.</summary>
    API_FUNCTION() Array<RenderPipelineCompositorParameter> GetCompositorParameters(const String& compositorName) const;
    API_FUNCTION() Array<RenderPipelineCompositorParameterGroup> GetCompositorParameterGroups(const String& compositorName) const;
    /// <summary>Gets one view's override, or its asset default when no override exists.</summary>
    API_FUNCTION() Variant GetCompositorParameterValue(const String& compositorName,const String& name,SceneRenderTask* task = nullptr) const;
    /// <summary>Validates and updates one view without recompiling or editing the asset.</summary>
    API_FUNCTION() bool SetCompositorParameter(SceneRenderTask* task,const String& compositorName,const String& name,const Variant& value);
    API_FUNCTION() void ResetCompositorParameters(SceneRenderTask* task,const String& compositorName);
    Array<RenderStageResource> GetParameterResourceTypes(int32 compositorIndex) const;
    Variant GetSharedValue(const String& name) const;

    Array<RenderPipelineCompositor> Compositors;
    RenderTransformRegistry Transforms;

    /// <summary>Gets the proxy's transform identity, or an invalid ID for a stale proxy handle.</summary>
    API_FUNCTION() RenderTransformID GetProxyTransformID(uint64 proxyID) const;
    /// <summary>Refreshes a registered producer's canonical world transform.</summary>
    API_FUNCTION() bool UpdateProxyTransform(uint64 proxyID);
    /// <summary>Global structured transform buffer, allocated lazily by WorldWarpStage.</summary>
    API_FUNCTION() GPUBuffer* GetTransformBuffer() const { return Transforms.GetBuffer(); }

    /// <summary>
    /// Returns the resource ports exposed by this pipeline's World node.
    /// </summary>
    API_FUNCTION() virtual Array<RenderStageResource> GetResourceTypes() const;

    /// <summary>Resource ports for the separate editor viewport rendering path.</summary>
    API_FUNCTION() virtual Array<RenderStageResource> GetEditorResourceTypes() const;

    /// <summary>True only while executing an editor viewport. Game/capture views always use World.</summary>
    bool IsEditorWorld() const;

#if USE_EDITOR
    /// <summary>Removes EditorWorld-dependent stages and connections from a copy of a graph. Optional mix inputs remain disconnected.</summary>
    static bool StripEditorWorld(RenderPipelineCompositorGraph& graph);
    /// <summary>Builds game graphs without changing the editable asset or its live compiled stages.</summary>
    bool GetCookedCompositorGraphs(Array<RenderPipelineCompositorGraph>& graphs) const;
#endif

    /// <summary>
    /// Saved graph configuration for each compositor.
    /// </summary>
    API_PROPERTY(Attributes="Serialize, HideInEditor") Array<RenderPipelineCompositorGraph> GetCompositorGraphs() const;
    API_PROPERTY() void SetCompositorGraphs(const Array<RenderPipelineCompositorGraph>& value);

    /// <summary>The compositor graph selected for execution. Saved with the pipeline asset.</summary>
    API_PROPERTY(Attributes="Serialize, HideInEditor") int32 GetActiveCompositorIndex() const { return SelectedCompositorIndex; }
    API_PROPERTY() void SetActiveCompositorIndex(int32 value);

    /// <summary>Returns compositor names in selector order, using a numbered name for unnamed graphs.</summary>
    API_FUNCTION() Array<String> GetCompositorsNames() const;

    /// <summary>Selects the game compositor by exact name. Returns false without changes when not found or during execution.</summary>
    API_FUNCTION() bool SetCompositorByName(const String& name);

    /// <summary>
    /// Resolves the compositor's Output connection through the shared resource pool.
    /// </summary>
    API_FUNCTION() GPUResource* GetCompositorOutput(int32 compositorIndex) const;

    /// <summary>
    /// The runtime routing name, derived from the pipeline asset filename without its extension.
    /// </summary>
    API_PROPERTY() String GetNameTag() const;
public:
    ~RenderPipeline();
public:
    /// <summary>
    /// Executes this instance of pipeline.
    /// </summary>
    void Execute(SceneRenderTask* task = nullptr);

    /// <summary>Returns borrowed proxies from the World Objects port.</summary>
    Array<IRenderPipelineDataProxy*> GetSharedDataProxies(const String& name, const String& typeTag) const;

    /// <summary>Returns borrowed GBuffer storage for the active graph view.</summary>
    const RenderPipelineWorldResources* GetSharedWorldResources(const String& name) const;
    const RenderPipelineViewSettings* GetSharedViewSettings(const String& name) const;
    RenderPipelineDrawCommands* GetSharedDrawCommands(const String& name) const;
    const RenderPipelineGeometryVisibility* GetSharedGeometryVisibility(const String& name) const;
    const RenderPipelineLightVisibility* GetSharedLightVisibility(const String& name) const;
    RenderPipelineShadowData* GetSharedShadows(const String& name) const;
    const RenderPipelineDebugDrawData* GetSharedDebugDrawData(const String& name) const;
    RenderBuffers* GetSharedRenderBuffers(const String& name) const;
    const RenderPipelineViewpoint* GetSharedViewpoint(const String& name) const;

    /// <summary>
    /// Registers a borrowed GPU resource. Passing null removes the binding.
    /// </summary>
    API_FUNCTION() bool SetSharedResource(const String& name, GPUResource* resource);

    /// <summary>
    /// Returns the live resource bound to a shared name, or null.
    /// </summary>
    API_FUNCTION() GPUResource* GetSharedResource(const String& name) const;

    /// <summary>
    /// Called on after asset is loaded load shaders here, DONT DO SYNC LOAD HERE
    /// or it will slow down the engine init
    /// GetInitializationStatus() needs to return proper status when function is done
    /// </summary>
    API_FUNCTION() virtual void Init();

    /// <summary>
    /// Determines whether the scene rendering system is ready or felled to int
    /// </summary>
    API_FUNCTION() virtual RenderPipelineInitializationStatus GetInitializationStatus()
    {
        return InitializationStatus;
    }

    /// <summary>
    /// Begins a frame and invokes the pipeline stages' frame-begin callbacks.
    /// Call before submitting data and executing the pipeline.
    /// </summary>
    API_FUNCTION() virtual void BeginFrame(GPUContext* RefContext);

    /// <summary>
    /// Prepares each camera and renders its view through the stage graph.
    /// </summary>
    API_FUNCTION() virtual void Render(GPUContext* RefContext);

    /// <summary>
    /// Ends CPU-side frame processing and invokes the stages' frame-end callbacks.
    /// This does not imply that the GPU has finished using submitted resources.
    /// </summary>
    API_FUNCTION() virtual void EndFrame(GPUContext* RefContext);

    /// <summary>
    /// Takes ownership on entry. Unsupported proxies are destroyed and return a zero ID.
    /// Call on the main thread with a native proxy allocated using New.
    /// </summary>
    virtual bool Register(IRenderPipelineDataProxy* proxy, uint64& outProxyID);

    /// <summary>
    /// Notifies the pipeline that the registered proxy's data has changed.
    /// The pipeline may use this notification to refresh derived data such as
    /// acceleration structures, voxel volumes, mesh SDFs, or greedy runtime lightmaps.
    /// </summary>
    /// <param name="proxyID">The ID returned when the proxy was registered.</param>
    /// <param name="changeFlags">A bitmask describing what changed.</param>
    API_FUNCTION() virtual void OnProxyEdited(uint64 proxyID, uint32 changeFlags);

    /// <summary>
    /// Destroys a registered proxy on the main thread and returns true if it was removed.
    /// </summary>
    API_FUNCTION() virtual bool UnRegister(uint64 proxyID);

    /// <summary>
    /// FORCE STOP of rendering pipeline 
    /// used by light map baker to stop beak or 
    /// in normal rendering in case out of memory
    /// </summary>
    API_FUNCTION() virtual void Abort(LogType InLevel,const String& InReason, FatalErrorType InFatalErrorType = FatalErrorType::None);

    API_FUNCTION() void Abort();

};
