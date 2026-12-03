// Copyright (c) Wojciech Figat. All rights reserved.

#include "../RenderPipeline.h"
#include "../Stages/RenderPipelineStage.h"
#include "../Stages/ReflectionsTracingStage.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPUPipelineState.h"
#include "Engine/Graphics/Shaders/GPUShader.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include "Engine/Core/Log.h"
#include "Engine/Profiler/Profiler.h"
#include "Engine/Engine/Engine.h"

Float2 RenderPipeline::GetScreenReflectionCoverage(SceneRenderTask* task) const
{
    const String name = task && task->RenderPipelineCompositor.HasChars() ? task->RenderPipelineCompositor
        : task && task->RenderPipelineSource == RenderPipelineViewSource::EditorWorld ? EditorCompositor : GameCompositor;
    for (const auto& compositor : Compositors)
        if (compositor.Graph.Name == name)
        for (auto* stage : compositor.Stages)
            if (auto* screen = dynamic_cast<ReflectionsTracingStage*>(stage))
            {
                const Float2 value = screen->GetCoverage(task);
                if (value.Y >= 0) return value;
            }
    return Float2(-1);
}

namespace
{
    constexpr const Char* WorldObjectsName = TEXT("Scene.Objects");
    constexpr const Char* EditorObjectsName = TEXT("EditorScene.Objects");
    constexpr const Char* WorldObjectsTypeTag = TEXT("DataProxy");

    // Dynamic names require the scoped profiler API rather than TEXT(literal) macros.
    struct V2ProfileScope
    {
#if COMPILE_WITH_PROFILER
        ScopeProfileBlockCPU CPU;
        ScopeProfileBlockGPU GPU;
        explicit V2ProfileScope(const String& name)
            : CPU(name.HasChars() ? name.Get() : TEXT("Unnamed V2 scope"))
            , GPU(name.HasChars() ? name.Get() : TEXT("Unnamed V2 scope"))
        {
        }
#else
        explicit V2ProfileScope(const String&) {}
#endif
    };
}

RenderPipeline::RenderPipeline(const SpawnParams& params)
    : ScriptingObject(params)
{
    Compositors.AddOne().Graph.Name = TEXT("Game");
    Compositors.AddOne().Graph.Name = TEXT("Editor");
}

RenderPipeline::~RenderPipeline()
{
    SAFE_DELETE_GPU_RESOURCE(DepthPreviewPS);
    SAFE_DELETE_GPU_RESOURCE(ColorOutputPS);
    for (auto& compositor : Compositors)
        ReleaseCompositor(compositor);
    DisposingProxies = true;
    auto proxies = MoveTemp(RenderPipelineDataProxys);
    for (const auto& entry : proxies)
        Delete(entry.Value);
}

bool RenderPipeline::SupportsProxy(const IRenderPipelineDataProxy& proxy) const
{
    return proxy.GetTypeID().HasChars();
}

IRenderPipelineDataProxy* RenderPipeline::FindProxy(uint64 proxyID) const
{
    const auto* proxy = RenderPipelineDataProxys.TryGet(proxyID);
    return proxy ? *proxy : nullptr;
}

bool RenderPipeline::Register(IRenderPipelineDataProxy* proxy, uint64& outProxyID)
{
    outProxyID = 0;
    if (!proxy)
        return false;

    if (DisposingProxies || !SupportsProxy(*proxy) || (FreeProxyIDs.IsEmpty() && NextProxySlot == 0))
    {
        Delete(proxy);
        return false;
    }

    auto transformID = proxy->GetRenderTransformID();
    if (transformID.IsValid())
    {
        if (!Transforms.IsValid(transformID))
        {
            Delete(proxy);
            return false;
        }
    }
    else if (auto* world = proxy->GetWorldTransform())
    {
        transformID = Transforms.Register(*world);
        if (!transformID.IsValid())
        {
            Delete(proxy);
            return false;
        }
        proxy->TransformID = transformID;
        proxy->OwnsTransformID = true;
    }
    constexpr uint64 generationStep = 1ull << 32;
    outProxyID = FreeProxyIDs.HasItems() ? FreeProxyIDs.Pop() + generationStep : generationStep | NextProxySlot++;
    RenderPipelineDataProxys.Add(outProxyID, proxy);
    OnProxyEdited(outProxyID, (uint32)RenderPipelineProxyChange::All);
    return true;
}

bool RenderPipeline::UnRegister(uint64 proxyID)
{
    auto* proxy = FindProxy(proxyID);
    if (!proxy)
        return false;

    if (proxy->OwnsTransformID)
        Transforms.Release(proxy->GetRenderTransformID());
    RenderPipelineDataProxys.Remove(proxyID);
    // Retire the slot when incrementing its generation would wrap.
    if (static_cast<uint32>(proxyID >> 32) != MAX_uint32)
        FreeProxyIDs.Add(proxyID);
    Delete(proxy);
    return true;
}

RenderTransformID RenderPipeline::GetProxyTransformID(uint64 proxyID) const
{
    const auto* proxy = FindProxy(proxyID);
    return proxy ? proxy->GetRenderTransformID() : RenderTransformID();
}

bool RenderPipeline::UpdateProxyTransform(uint64 proxyID)
{
    auto* proxy = FindProxy(proxyID);
    auto* world = proxy ? proxy->GetWorldTransform() : nullptr;
    const bool updated = world && Transforms.Update(proxy->GetRenderTransformID(), *world);
    if (updated) OnProxyEdited(proxyID, (uint32)(RenderPipelineProxyChange::Transform | RenderPipelineProxyChange::Bounds));
    return updated;
}

void RenderPipeline::OnProxyEdited(uint64 proxyID, uint32 changeFlags)
{
}

String RenderPipeline::GetNameTag() const
{ return NameTag; }

Array<RenderPipelineCompositorGraph> RenderPipeline::GetCompositorGraphs() const
{
    Array<RenderPipelineCompositorGraph> result;
    result.EnsureCapacity(Compositors.Count());
    for (const auto& compositor : Compositors)
        result.Add(compositor.Graph);
    return result;
}

Array<String> RenderPipeline::GetCompositorsNames() const
{
    Array<String> result;
    result.EnsureCapacity(Compositors.Count());
    for (int32 i = 0; i < Compositors.Count(); i++)
    {
        const auto& name = Compositors[i].Graph.Name;
        result.Add(name.HasChars() ? name : String::Format(TEXT("Compositor {0}"), i + 1));
    }
    return result;
}

bool RenderPipeline::SetCompositorByName(const String& name)
{
    if (Executing)
        return false;
    const int32 index = GetCompositorsNames().Find(name);
    if (index < 0)
        return false;
    SetActiveCompositorIndex(index);
    GameCompositor=name;
    return true;
}

void RenderPipeline::SetActiveCompositorIndex(int32 value)
{
    if (Executing)
        return;
    value = Math::Max(value, 0);
    if (SelectedCompositorIndex != value)
    {
        SelectedCompositorIndex = value;
        GraphsDirty = true;
    }
}

namespace
{
    // Upgrade saved compositors once. Existing draw outputs and downstream routes keep their identities.
    void UpgradeGeometryStages(RenderPipelineCompositorGraph& graph)
    {
        uint32 next = 1;
        for (const auto& node : graph.StageNodes) next = Math::Max(next, node.Id + 1);
        for (const auto& node : graph.RerouteNodes) next = Math::Max(next, node.Id + 1);
        const int32 count = graph.StageNodes.Count();
        for (int32 i = 0; i < count; i++)
        {
            const auto draw = graph.StageNodes[i];
            const bool forward = draw.TypeName == TEXT("FlaxEngine.ForwardStage");
            if (!forward && draw.TypeName != TEXT("FlaxEngine.GBufferStage")) continue;
            bool upgraded = false;
            Array<RenderPipelineGraphLink> inputs;
            for (const auto& link : graph.Links)
                if (link.Target == draw.Id)
                {
                    inputs.Add(link);
                    if (link.TargetPort == TEXT("Batches")) upgraded = true;
                }
            if (upgraded) continue;
            const float width = forward ? 780.0f : 1170.0f;
            for (auto& node : graph.StageNodes) if (node.Position.X >= draw.Position.X) node.Position.X += width;
            for (auto& node : graph.RerouteNodes) if (node.Position.X >= draw.Position.X) node.Position.X += width;
            if (graph.OutputPosition.X >= draw.Position.X) graph.OutputPosition.X += width;
            if (graph.ParametersPosition.X >= draw.Position.X) graph.ParametersPosition.X += width;
            auto addNode = [&](const Char* type, const Float2& position, const String& settings) -> uint32
            {
                auto& node = graph.StageNodes.AddOne(); node.Id = next++; node.TypeName = type;
                node.Position = position; node.Settings = settings;
                return node.Id;
            };
            auto connect = [&](uint32 source, const String& output, uint32 target, const String& input)
            {
                auto& link = graph.Links.AddOne(); link.Source = source; link.SourcePort = output;
                link.Target = target; link.TargetPort = input;
            };
            const uint32 prepare = forward ? 0 : addNode(TEXT("FlaxEngine.ViewPreparationStage"), draw.Position, draw.Settings);
            const uint32 lod = addNode(TEXT("FlaxEngine.LODSelectionStage"), draw.Position + Float2(forward ? 0.0f : 390.0f, 0), forward ? TEXT("{\"Forward\":true}") : TEXT(""));
            const uint32 batch = addNode(TEXT("FlaxEngine.BatchStage"), draw.Position + Float2(forward ? 390.0f : 780.0f, 0), TEXT(""));
            for (int32 j = graph.Links.Count() - 1; j >= 0; j--)
            {
                const auto& link = graph.Links[j];
                if (link.Target != draw.Id) continue;
                if (link.TargetPort == TEXT("Objects") || link.TargetPort == TEXT("Geometry Visibility") ||
                    (!forward && (link.TargetPort == TEXT("Viewpoint") || link.TargetPort == TEXT("Temporal AA") || link.TargetPort == TEXT("Generate Motion Vectors")))) graph.Links.RemoveAt(j);
            }
            for (const auto& link : inputs)
            {
                const auto& port = link.TargetPort;
                if (port == TEXT("Enable"))
                {
                    if (prepare) connect(link.Source, link.SourcePort, prepare, port);
                    connect(link.Source, link.SourcePort, lod, port); connect(link.Source, link.SourcePort, batch, port);
                }
                else if (port == TEXT("Objects") || port == TEXT("Geometry Visibility")) connect(link.Source, link.SourcePort, lod, port);
                else if (port == TEXT("Settings"))
                {
                    if (prepare) connect(link.Source, link.SourcePort, prepare, port);
                    connect(link.Source, link.SourcePort, lod, port);
                }
                else if (forward && (port == TEXT("Viewpoint") || port == TEXT("GBuffer"))) connect(link.Source, link.SourcePort, lod, port);
                else if (!forward && (port == TEXT("Viewpoint") || port == TEXT("Temporal AA") || port == TEXT("Generate Motion Vectors"))) connect(link.Source, link.SourcePort, prepare, port);
            }
            if (prepare)
            {
                connect(prepare, TEXT("Viewpoint"), lod, TEXT("Viewpoint")); connect(prepare, TEXT("GBuffer"), lod, TEXT("GBuffer"));
                connect(prepare, TEXT("Viewpoint"), draw.Id, TEXT("Viewpoint")); connect(prepare, TEXT("GBuffer"), draw.Id, TEXT("GBuffer"));
                connect(prepare, TEXT("Color"), draw.Id, TEXT("Color"));
            }
            connect(lod, TEXT("Selected Geometry"), batch, TEXT("Selected Geometry"));
            connect(batch, TEXT("Batches"), draw.Id, TEXT("Batches"));
        }
    }
}

void RenderPipeline::SetCompositorGraphs(const Array<RenderPipelineCompositorGraph>& value)
{
    if (Executing)
    {
        LOG(Warning, "Cannot replace a compositor graph during its execution.");
        return;
    }
    for (auto& compositor : Compositors)
        ReleaseCompositor(compositor);
    GraphsDirty = true;
    Compositors.Resize(value.Count());
    SelectedCompositorIndex = Compositors.HasItems() ? Math::Min(SelectedCompositorIndex, Compositors.Count() - 1) : 0;
    for (int32 i = 0; i < value.Count(); i++)
    {
        auto& graph = Compositors[i].Graph;
        graph = value[i];
        for (int32 j = graph.Links.Count() - 1; j >= 0; j--)
        {
            auto& link = graph.Links[j];
            const RenderPipelineGraphStage* target = nullptr;
            const RenderPipelineGraphStage* source = nullptr;
            for (const auto& node : graph.StageNodes)
            {
                if (node.Id == link.Target) target = &node;
                if (node.Id == link.Source) source = &node;
            }
            // Color targets now belong to GBufferStage; remove the former allocation wire.
            if (source && target && source->TypeName == TEXT("FlaxEngine.CameraToViewpointStage")
                && target->TypeName == TEXT("FlaxEngine.GBufferStage") && link.SourcePort == TEXT("Render Target")
                && link.TargetPort == TEXT("Color Target"))
            {
                graph.Links.RemoveAt(j);
                continue;
            }
            const bool viewTarget = target && (target->TypeName == TEXT("FlaxEngine.WorldWarpStage")
                || target->TypeName == TEXT("FlaxEngine.FrustumCullingStage") || target->TypeName == TEXT("FlaxEngine.ZSortingStage"));
            if (viewTarget && source && source->TypeName == TEXT("FlaxEngine.CameraToViewpointStage")
                && (link.TargetPort == TEXT("Origin") || link.TargetPort == TEXT("Frustum") || link.TargetPort == TEXT("View Matrix")))
            {
                link.SourcePort = TEXT("Viewpoint");
                link.TargetPort = TEXT("Viewpoint");
            }
            for (int32 k = j + 1; k < graph.Links.Count(); k++)
            {
                const auto& other = graph.Links[k];
                if (other.Source == link.Source && other.Target == link.Target && other.SourcePort == link.SourcePort && other.TargetPort == link.TargetPort)
                {
                    graph.Links.RemoveAt(j);
                    break;
                }
            }
        }
        UpgradeGeometryStages(graph);
    }
}

Array<RenderStageResource> RenderPipeline::GetResourceTypes() const
{
    Array<RenderStageResource> resources;
    auto& objects = resources.AddOne();
    objects.Name = TEXT("Objects");
    objects.Type = RenderGraphResourceType::DataProxies;
    objects.SharedResourceName = WorldObjectsName;
    objects.TypeTag = WorldObjectsTypeTag;

    return resources;
}

Array<RenderStageResource> RenderPipeline::GetEditorResourceTypes() const
{
    auto resources = GetResourceTypes();
    for (auto& resource : resources)
        resource.SharedResourceName = TEXT("Editor") + resource.SharedResourceName;
    return resources;
}

bool RenderPipeline::IsEditorWorld() const
{
#if USE_EDITOR
    return ActiveRenderTask && ActiveRenderTask->RenderPipelineSource == RenderPipelineViewSource::EditorWorld;
#else
    return false;
#endif
}

bool RenderPipeline::IsStageActive(const RenderPipelineCompositor::StageState& state) const
{
    const uint8 source = IsEditorWorld() ? 2 : 1;
    return (state.Sources & ~source) == 0;
}

GPUResource* RenderPipeline::GetCompositorOutput(int32 compositorIndex) const
{
    return compositorIndex >= 0 && compositorIndex < Compositors.Count() && Compositors[compositorIndex].Valid
        ? GetSharedResource(Compositors[compositorIndex].OutputBinding) : nullptr;
}

Array<IRenderPipelineDataProxy*> RenderPipeline::GetSharedDataProxies(const String& name, const String& typeTag) const
{
    if ((name == WorldObjectsName || name == EditorObjectsName) && (typeTag.IsEmpty() || typeTag == WorldObjectsTypeTag))
    {
        Array<IRenderPipelineDataProxy*> result;
        if ((name == EditorObjectsName) != IsEditorWorld())
            return result;
        result.EnsureCapacity(RenderPipelineDataProxys.Count());
        for (const auto& entry : RenderPipelineDataProxys)
            if (entry.Value->IsVisible(ActiveRenderTask))
                result.Add(entry.Value);
        return result;
    }
    for (const auto& compositor : Compositors)
    {
        for (auto* stage : compositor.Stages)
        {
            if (!stage || !IsOutputAvailable(stage))
                continue;
            for (const auto& output : stage->GetOutputs())
            {
                if (output.Type == RenderGraphResourceType::DataProxies && output.SharedResourceName == name && (typeTag.IsEmpty() || output.TypeTag.IsEmpty() || output.TypeTag == typeTag))
                    return stage->GetOutputDataProxies(output.Name);
            }
        }
    }
    return {};
}

const RenderPipelineViewpoint* RenderPipeline::GetSharedViewpoint(const String& name) const
{
    for (const auto& compositor : Compositors)
    {
        for (auto* stage : compositor.Stages)
        {
            if (!stage || !IsOutputAvailable(stage))
                continue;
            for (const auto& output : stage->GetOutputs())
            {
                if (output.Type == RenderGraphResourceType::Viewpoint && output.SharedResourceName == name)
                    return stage->GetOutputViewpoint(output.Name, ActiveViewpointIndex);
            }
        }
    }
    return nullptr;
}

bool RenderPipeline::SetSharedResource(const String& name, GPUResource* resource)
{
    if (name.IsEmpty())
        return false;
    if (resource)
        SharedResources[name] = resource;
    else
        SharedResources.Remove(name);
    return true;
}

GPUResource* RenderPipeline::GetSharedResource(const String& name) const
{
    for (const auto& compositor : Compositors)
    {
        for (auto* stage : compositor.Stages)
        {
            if (!stage || !IsOutputAvailable(stage))
                continue;
            for (const auto& output : stage->GetOutputs())
            {
                if (static_cast<uint32>(output.Type) <= static_cast<uint32>(RenderGraphResourceType::Buffer)
                    && output.SharedResourceName == name)
                {
                    if (const auto* resource = SharedResources.TryGet(name))
                        return resource->Get();
                    return stage->GetOutputGPUResource(output.Name, ActiveViewpointIndex);
                }
            }
        }
    }
    for (const auto& compositor : Compositors)
        for (auto* stage : compositor.Stages)
            for (const auto& output : stage->GetOutputs())
                if (output.SharedResourceName == name)
                    return nullptr;
    if (const auto* resource = SharedResources.TryGet(name))
        return resource->Get();
    return nullptr;
}

void RenderPipeline::Init()
{
    AbortRequested = false;
    InitializationStatus = CompileCompositors() ? Ready : Failed;
}

void RenderPipeline::BeginFrame(GPUContext* context)
{
    if (GraphsDirty)
        Init();
    for (auto& compositor : Compositors)
    {
        if (!compositor.Valid)
            continue;
        for (int32 i = 0; i < compositor.Stages.Count(); i++)
        {
            compositor.StageStates[i].Completed = false;
            compositor.StageStates[i].Began = false;
        }
    }
}

void RenderPipeline::Render(GPUContext* context)
{
    const int32 executionIndex = OverrideCompositorIndex >= 0 ? OverrideCompositorIndex : SelectedCompositorIndex;
    for (int32 compositorIndex = 0; compositorIndex < Compositors.Count(); compositorIndex++)
    {
        if (compositorIndex != executionIndex)
            continue;
        auto& compositor = Compositors[compositorIndex];
        if (!compositor.Valid || AbortRequested)
            continue;
        V2ProfileScope compositorScope(compositor.Graph.Name);
        const auto run = [&](int32 index)
        {
            auto& state = compositor.StageStates[index];
            if (!IsStageActive(state))
                return StageResult::Skipped;
            for (const auto& edge : compositor.Dependencies)
                if (edge.Target == index && !edge.Optional && !compositor.StageStates[edge.Source].Completed)
                    return StageResult::Skipped;
            auto* stage = compositor.Stages[index];
            if (!(bool)stage->GetInputValue(this,TEXT("Enable"),Variant(true)))
                return StageResult::Skipped;
            V2ProfileScope stageScope(stage->GetNameTag());
            if (!state.Began)
            {
                stage->OnBeginFrame(this);
                state.Began = true;
            }
            const auto result = stage->Render(this);
            state.Completed = result == StageResult::Completed;
            if (result == StageResult::Failed && !state.FailureLogged)
            {
                LOG(Warning, "Render stage '{0}' failed in compositor '{1}'.", stage->GetNameTag(), compositor.Graph.Name);
                state.FailureLogged = true;
            }
            return result;
        };
        ActiveViewpointIndex = 0;
        bool failed = false;
        bool hasViews = false;
        int32 viewCount = 0;
        for (int32 i = 0; i < compositor.Stages.Count() && !AbortRequested; i++)
        {
            if (compositor.StageStates[i].PerView)
                continue;
            if (run(i) == StageResult::Failed)
            {
                failed = true;
                break;
            }
            const int32 count = compositor.Stages[i]->GetViewpointCount();
            if (count >= 0)
            {
                hasViews = true;
                if (compositor.StageStates[i].Completed)
                    viewCount = Math::Max(viewCount, count);
            }
        }
        if (failed)
            continue;
        if (!hasViews)
            viewCount = 1;
        for (int32 view = 0; view < viewCount && !AbortRequested; view++)
        {
            ActiveViewpointIndex = view;
            for (auto& state : compositor.StageStates)
                if (state.PerView)
                    state.Completed = false;
            bool viewFailed = false;
            for (int32 i = 0; i < compositor.Stages.Count() && !AbortRequested; i++)
            {
                if (compositor.StageStates[i].PerView && run(i) == StageResult::Failed)
                {
                    viewFailed = true;
                    break;
                }
            }
            if (viewFailed || AbortRequested || !ActiveRenderTask)
                continue;
            auto* output = dynamic_cast<GPUTexture*>(GetSharedResource(compositor.OutputBinding));
            auto* destination = ActiveRenderTask->GetOutputView();
            if (output && destination && output->View() != destination)
            {
                context->ResetRenderTarget();
                context->ResetSR();
                auto viewport = ActiveRenderTask->GetOutputViewport();
                // Hardware-depth debug outputs (including square atlases) must not stretch to the scene aspect ratio.
                if (output->IsDepthStencil())
                {
                    const float scale = Math::Min(viewport.Width / output->Width(), viewport.Height / output->Height());
                    const float width = output->Width() * scale, height = output->Height() * scale;
                    viewport.X += (viewport.Width - width) * 0.5f;
                    viewport.Y += (viewport.Height - height) * 0.5f;
                    viewport.Width = width;
                    viewport.Height = height;
                }
                context->SetViewportAndScissors(viewport);
                context->SetRenderTarget(destination);
                if (output->IsDepthStencil())
                {
                    if (!DepthPreviewPS)
                        DepthPreviewPS = GPUDevice::Instance->CreatePipelineState();
                    if (!DepthPreviewPS->IsValid())
                    {
                        auto description = GPUPipelineState::Description::DefaultFullscreenTriangle;
                        description.PS = GPUDevice::Instance->QuadShader->GetPS("PS_DepthPreview");
                        if (!description.PS || DepthPreviewPS->Init(description))
                        {
                            context->ResetRenderTarget();
                            continue;
                        }
                    }
                    context->BindSR(0, output);
                    context->SetState(DepthPreviewPS);
                    context->DrawFullscreenTriangle();
                }
                else
                {
                    const auto format = destination->GetFormat();
                    const bool srgb = format == PixelFormat::R8G8B8A8_UNorm_sRGB || format == PixelFormat::B8G8R8A8_UNorm_sRGB ||
                                      format == PixelFormat::B8G8R8X8_UNorm_sRGB;
                    const bool unorm8 = srgb || format == PixelFormat::R8G8B8A8_UNorm || format == PixelFormat::B8G8R8A8_UNorm ||
                                        format == PixelFormat::B8G8R8X8_UNorm;
                    const float codeStep = unorm8 ? 1.0f / 255.0f : format == PixelFormat::R10G10B10A2_UNorm ? 1.0f / 1023.0f : 0;
                    if (codeStep > 0)
                    {
                        if (!ColorOutputPS)
                            ColorOutputPS = GPUDevice::Instance->CreatePipelineState();
                        if (!ColorOutputPS->IsValid())
                        {
                            auto description = GPUPipelineState::Description::DefaultFullscreenTriangle;
                            description.PS = GPUDevice::Instance->QuadShader->GetPS("PS_CopyDither");
                            if (!description.PS || ColorOutputPS->Init(description))
                            {
                                context->ResetRenderTarget();
                                continue;
                            }
                        }
                        const Float4 parameters(codeStep, srgb ? 1.0f : 0.0f, 0, 0);
                        auto* cb = GPUDevice::Instance->QuadShader->GetCB(0);
                        context->UpdateCB(cb, &parameters);
                        context->BindCB(0, cb);
                        context->BindSR(0, output);
                        context->SetState(ColorOutputPS);
                        context->DrawFullscreenTriangle();
                    }
                    else
                        context->Draw(output);
                }
                context->ResetRenderTarget();
            }
        }
    }
}

void RenderPipeline::EndFrame(GPUContext* context)
{
    for (auto& compositor : Compositors)
        if (compositor.Valid)
            for (int32 i = 0; i < compositor.Stages.Count(); i++)
                if (compositor.StageStates[i].Began)
                    compositor.Stages[i]->OnEndFrame(this);
}

void RenderPipeline::Abort(LogType InLevel, const String& InReason, FatalErrorType InFatalErrorType)
{
    AbortRequested = true;
    switch (InLevel)
    {
    case LogType::Info:
        //who cares
        break;
    case LogType::Warning:
        //ops
    case LogType::Error:
        //we are probably fine...
        Log::Logger::Write(InLevel, L"Rendering on \"{0}\" rendering pipeline, has been aborted" "\nReason: {1}", GetNameTag(), InReason);
        break;
    case LogType::Fatal:
        //KaaaBOOOOM ?
        Log::Logger::Write(InLevel, L"Rendering on \"{0}\" rendering pipeline, has been aborted" "\nReason: {1}", GetNameTag(), InReason);
        Engine::Exit(-1, InFatalErrorType);
        break;
    }
}

void RenderPipeline::Abort()
{
    Abort(LogType::Info, TEXT("Abort triggered"));
}

bool RenderPipeline::ExecuteCompositor(SceneRenderTask* task, const String& name)
{
    if (Executing || !task)
        return false;
    if (GraphsDirty)
        Init();
    const int32 index = GetCompositorsNames().Find(name);
    if (index < 0)
        return false;
    if (!Compositors[index].Valid && !CompileCompositor(index))
        return false;
    OverrideCompositorIndex = index;
    Execute(task);
    OverrideCompositorIndex = -1;
    return GetSharedResource(Compositors[index].OutputBinding) != nullptr;
}

void RenderPipeline::Execute(SceneRenderTask* task)
{
    if (Executing || !GPUDevice::Instance)
        return;
    if (AbortRequested && !GraphsDirty)
        return;
    const int32 previousOverride = OverrideCompositorIndex;
    if (previousOverride < 0 && task)
    {
        if (GraphsDirty)
            Init();
        const String& automatic = task->RenderPipelineSource == RenderPipelineViewSource::EditorWorld ? EditorCompositor : GameCompositor;
        const String& requested = task->RenderPipelineCompositor.HasChars() ? task->RenderPipelineCompositor : automatic;
        int32 index = GetCompositorsNames().Find(requested);
        if (index<0) index=GetCompositorsNames().Find(automatic);
        if (index >= 0)
        {
            if (!Compositors[index].Valid && !CompileCompositor(index))
                ReleaseCompositor(Compositors[index]);
            if (Compositors[index].Valid)
                OverrideCompositorIndex = index;
        }
    }
    Executing = true;
    ActiveRenderTask = task;
    const auto context = GPUDevice::Instance->GetMainContext();
    context->ResetState();
    context->FlushState();
    if (task && task->GetOutputView())
    {
        // Restrict clearing to this task's viewport, preserving other views sharing the destination.
        auto* black = GPUDevice::Instance->GetDefaultBlackTexture();
        if (black && black->IsAllocated())
        {
            context->SetViewportAndScissors(task->GetOutputViewport());
            context->SetRenderTarget(task->GetOutputView());
            context->Draw(black);
            context->ResetRenderTarget();
        }
    }
    BeginFrame(context);
    if (InitializationStatus == Ready && !AbortRequested)
        Render(context);
    EndFrame(context);
    ActiveRenderTask = nullptr;
    Executing = false;
    OverrideCompositorIndex = previousOverride;
}

RenderBuffers* RenderPipeline::GetSharedRenderBuffers(const String& name) const
{
    for (const auto& compositor : Compositors)
        for (auto* stage : compositor.Stages)
        {
            if (!stage || !IsOutputAvailable(stage)) continue;
            for (const auto& output : stage->GetOutputs())
                if (output.Type == RenderGraphResourceType::GBuffer && output.SharedResourceName == name)
                    return stage->GetOutputRenderBuffers(output.Name, ActiveViewpointIndex);
        }
    return nullptr;
}

RenderPipelineDrawCommands* RenderPipeline::GetSharedDrawCommands(const String& name) const
{
    for (const auto& compositor : Compositors) for (auto* stage : compositor.Stages)
        if (stage && IsOutputAvailable(stage)) for (const auto& port : stage->GetOutputs())
            if ((port.Type == RenderGraphResourceType::SelectedGeometry || port.Type == RenderGraphResourceType::DrawBatches) && port.SharedResourceName == name) return stage->GetOutputDrawCommands(port.Name, ActiveViewpointIndex);
    return nullptr;
}

const RenderPipelineGeometryVisibility* RenderPipeline::GetSharedGeometryVisibility(const String& name) const
{
    for (const auto& compositor : Compositors) for (auto* stage : compositor.Stages)
        if (stage && IsOutputAvailable(stage)) for (const auto& port : stage->GetOutputs())
            if (port.Type == RenderGraphResourceType::GeometryVisibility && port.SharedResourceName == name) return stage->GetOutputGeometryVisibility(port.Name, ActiveViewpointIndex);
    return nullptr;
}

const RenderPipelineLightVisibility* RenderPipeline::GetSharedLightVisibility(const String& name) const
{
    for (const auto& compositor : Compositors) for (auto* stage : compositor.Stages)
        if (stage && IsOutputAvailable(stage)) for (const auto& port : stage->GetOutputs())
            if (port.Type == RenderGraphResourceType::LightVisibility && port.SharedResourceName == name)
                return stage->GetOutputLightVisibility(port.Name, ActiveViewpointIndex);
    return nullptr;
}

RenderPipelineShadowData* RenderPipeline::GetSharedShadows(const String& name) const
{
    for (const auto& compositor : Compositors)
        for (auto* stage : compositor.Stages)
        {
            if (!stage || !IsOutputAvailable(stage)) continue;
            for (const auto& output : stage->GetOutputs())
                if (output.Type == RenderGraphResourceType::Shadows && output.SharedResourceName == name)
                    return stage->GetOutputShadows(output.Name, ActiveViewpointIndex);
        }
    return nullptr;
}

const RenderPipelineViewSettings* RenderPipeline::GetSharedViewSettings(const String& name) const
{
    for (const auto& compositor : Compositors) for (auto* stage : compositor.Stages)
        if (stage && IsOutputAvailable(stage)) for (const auto& port : stage->GetOutputs())
            if (port.Type == RenderGraphResourceType::ViewSettings && port.SharedResourceName == name) return stage->GetOutputViewSettings(port.Name,ActiveViewpointIndex);
    return nullptr;
}

const RenderPipelineWorldResources* RenderPipeline::GetSharedWorldResources(const String& name) const
{
    for (const auto& compositor : Compositors) for (auto* stage : compositor.Stages)
        if (stage && IsOutputAvailable(stage)) for (const auto& port : stage->GetOutputs())
            if (port.Type == RenderGraphResourceType::WorldLighting && port.SharedResourceName == name) return stage->GetOutputWorldResources(port.Name,ActiveViewpointIndex);
    return nullptr;
}

const RenderPipelineDebugDrawData* RenderPipeline::GetSharedDebugDrawData(const String& name) const
{
    for (const auto& compositor : Compositors)
        for (auto* stage : compositor.Stages)
            if (stage && IsOutputAvailable(stage))
                for (const auto& port : stage->GetOutputs())
                    if (port.Type == RenderGraphResourceType::DebugDraw && port.SharedResourceName == name)
                        return stage->GetOutputDebugDrawData(port.Name, ActiveViewpointIndex);
    return nullptr;
}

bool RenderPipeline::SupportsShadingModel(MaterialShadingModel model) const
{
    const uint32 index = (uint32)model;
    return index < 32 && ((uint32)SupportedShadingModels & (1u << index)) != 0;
}

String RenderPipeline::GetDefaultMaterialInputSupportReason(int32 type, int32 kind, int32 index)
{
    const Char* required = nullptr;
    switch (type)
    {
    case 2000: required = TEXT("ambient occlusion queries"); break;
    case 2002: required = TEXT("bevel normal queries"); break;
    case 2005: required = TEXT("curve/strand attributes"); break;
    case 2009: required = TEXT("ray path state"); break;
    case 2012: required = TEXT("point cloud attributes"); break;

    case 2019: required = TEXT("volume grid attributes"); break;
    case 2020: if(GPUDevice::Instance && !GPUDevice::Instance->Limits.HasGeometryShaders)required=TEXT("geometry shaders for triangle wireframe"); break;



    case 2108: required = TEXT("ray intersection queries"); break;
    case 2413: required = TEXT("film/matte compositing"); break;
    // Light Output is evaluated by the cached directional-emission renderer.
    case 2427: case 2429: required = TEXT("Freestyle stroke rendering"); break;

    }
    if(kind==2&&((type==2405&&index==0)||((type==2417||type==2419)&&index==0)))required=TEXT("path-tracer-specific physical model selection; V2 uses realtime hair lobes/Henyey-Greenstein");
    if(kind==1&&((type==2402&&(index==8||index==9))||(type==2406&&(index==10||index==11))))required=TEXT("thin-film interference");
    if ((kind == 1 || kind == 2) && type == 2418 && (index == 1 || index == 3 || index == 11)) required = TEXT("named simulation volume grids; use procedural material inputs");

    if (kind == 1 && type == 2007 && (index == 69 || index == 71 || index == 72)) required = TEXT("mesh parametric, pointiness or island attributes");
    if (kind == 1 && type == 2010 && index >= 65 && index <= 68) required = TEXT("object colour/pass-index attributes");
    if (kind == 2 && type == 2004 && index == 0) required = TEXT("named colour layers");
    if (kind == 2 && type == 2015 && (index == 0 || index == 1)) required = TEXT("object/instancer coordinate binding");
    if (kind == 2 && type == 2017 && (index == 0 || index == 1)) required = TEXT("named UV/instancer binding");
    return required ? String::Format(TEXT("Unsupported by this pipeline: {0}."), required) : String::Empty;
}

String RenderPipeline::GetMaterialInputSupportReason(int32 type, int32 kind, int32 index) const
{
    const RenderPipelineMaterialInputSupport* whole = nullptr;
    for (const auto& rule : MaterialInputSupport)
    {
        if (rule.NodeType != type) continue;
        if (rule.ElementKind == kind && (kind == 0 || rule.ElementIndex == index))
            return rule.Supported ? String::Empty : rule.Reason.HasChars() ? rule.Reason : TEXT("Input disabled by this render pipeline.");
        if (rule.ElementKind == 0) whole = &rule;
    }
    if (whole) return whole->Supported ? String::Empty : whole->Reason.HasChars() ? whole->Reason : TEXT("Node disabled by this render pipeline.");
    return GetDefaultMaterialInputSupportReason(type, kind, index);
}

uint32 RenderPipeline::GetMaterialInputSupportVersion() const
{
    uint32 hash = 17;
    for (const auto& rule : MaterialInputSupport)
    {
        hash = hash * 31 + (uint32)rule.NodeType;
        hash = hash * 31 + (uint32)rule.ElementKind;
        hash = hash * 31 + (uint32)rule.ElementIndex;
        hash = hash * 31 + (uint32)rule.Supported;
        hash = hash * 31 + GetHash(rule.Reason);
    }
    return hash;
}
