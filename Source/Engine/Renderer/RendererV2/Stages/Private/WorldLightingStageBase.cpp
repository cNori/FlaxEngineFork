// Copyright (c) Wojciech Figat. All rights reserved.
#include "../WorldLightingStageBase.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "../../RendererTypes/RPFlaxSpatialData.h"
#include "../../Proxys/IRenderPipelineLightDataProxy.h"
#include "../../Proxys/IRenderPipelineGeometryDataProxy.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Graphics/RenderTargetPool.h"
#include "Engine/Graphics/Textures/GPUTexture.h"

WorldLightingStageBase::WorldLightingStageBase(const SpawnParams& params) : RenderPipelineStage(params) {}
WorldLightingStageBase::~WorldLightingStageBase()
{
    for (auto* frame : Storage)
        ReleaseFrame(frame);
}
void WorldLightingStageBase::ReleaseFrame(Frame* frame)
{
    if (frame->Color)
        RenderTargetPool::Release(frame->Color);
    if (frame->Reflections)
        RenderTargetPool::Release(frame->Reflections);
    Delete(frame);
}
void WorldLightingStageBase::AddWorldInputs(bool objects, bool lights)
{
    if (objects)
        AddInput(TEXT("Objects"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
    if (lights)
    {
        AddInput(TEXT("Lights"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
        AddInput(TEXT("Particles"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
        AddInput(TEXT("Sky"), RenderGraphResourceType::CubeTexture, TEXT("Sky.Cubemap"));
    }
    AddInput(TEXT("Debug Mode"), RenderGraphResourceType::Integer, TEXT("Debug.WorldMode"));
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("View.Viewpoint"));
    AddInput(TEXT("GBuffer"), RenderGraphResourceType::GBuffer, TEXT("GBuffer.Buffers"));
    AddInput(TEXT("Settings"), RenderGraphResourceType::ViewSettings, TEXT("View.Settings"));
}
void WorldLightingStageBase::OnBeginFrame(RenderPipeline* pipeline)
{
    Frames.Clear();
    for (int i = Storage.Count() - 1; i >= 0; i--)
        if (Storage[i]->TaskID != Guid::Empty && !Storage[i]->Task)
        {
            ReleaseFrame(Storage[i]);
            Storage.RemoveAt(i);
        }
}
WorldLightingStageBase::Frame* WorldLightingStageBase::PrepareFrame(RenderPipeline* pipeline, const RenderPipelineWorldResources* input,
                                                                    RenderContext& context, bool geometry, bool lights)
{
    if (!pipeline || !GPUDevice::Instance || pipeline->ActiveViewpointIndex < 0)
        return nullptr;
    const int index = pipeline->ActiveViewpointIndex;
    while (index >= Frames.Count())
        Frames.Add(nullptr);
    const Guid taskID = pipeline->ActiveRenderTask ? pipeline->ActiveRenderTask->GetID() : Guid::Empty;
    Frame* frame = nullptr;
    for (auto* existing : Storage)
        if (existing->TaskID == taskID && existing->ViewIndex == index)
        {
            frame = existing;
            break;
        }
    if (!frame)
    {
        frame = New<Frame>();
        frame->Task = pipeline->ActiveRenderTask;
        frame->TaskID = taskID;
        frame->ViewIndex = index;
        Storage.Add(frame);
    }
    Frames[index] = frame;
    frame->Valid = false;
    frame->Output = nullptr; frame->Debug = nullptr;
    const auto* viewpoint = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    if (!PrepareWorldView(pipeline, viewpoint, GetInputRenderBuffers(pipeline, TEXT("GBuffer")),
                          GetInputViewSettings(pipeline, TEXT("Settings")), context))
        return nullptr;
    const int debugMode = (int)GetInputValue(pipeline, TEXT("Debug Mode"), Variant(-1));
    switch (debugMode)
    {
    case 26: context.View.Mode = ViewMode::GlobalSDF; break;
    case 27: context.View.Mode = ViewMode::GlobalSDFOverdraw; break;
    case 28: context.View.Mode = ViewMode::GlobalSurfaceAtlas; break;
    case 29: context.View.Mode = ViewMode::GlobalIllumination; break;
    }
    auto& scene = frame->Scene;
    scene.Buffers = context.Buffers;
    scene.Resources = input ? *input : RenderPipelineWorldResources();
    if (input && (input->Origin != context.View.Origin || input->ViewProjection != viewpoint->View * viewpoint->Projection))
    {
        RenderList::ReturnToPool(context.List);
        context.List = nullptr;
        return nullptr;
    }
    scene.Geometry = input ? input->Geometry : nullptr;
    scene.Resources.Origin = context.View.Origin;
    scene.Resources.ViewProjection = viewpoint->View * viewpoint->Projection;
    if (geometry)
    {
        scene.Build(GetInputDataProxies(pipeline, TEXT("Objects")), context);
        scene.Resources.Geometry = &scene;
    }
    if (auto* sky = dynamic_cast<GPUTexture*>(GetInputResource(pipeline, TEXT("Sky")))) scene.Sky = sky->ViewArray();
    else scene.Sky = nullptr;
    context.WorldScene = &scene;
    if (lights)
        for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Lights")))
            if (auto* light = proxy ? dynamic_cast<IRenderPipelineLightDataProxy*>(proxy->GetSourceProxy()) : nullptr)
                light->AppendLightData(context);
    if (lights)
        for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Particles")))
            if (auto* geometry = proxy ? dynamic_cast<IRenderPipelineGeometryDataProxy*>(proxy->GetSourceProxy()) : nullptr)
                geometry->SubmitLighting(context);
    scene.TrackLights(context);
    context.WorldScene = &scene;
    return frame;
}
void WorldLightingStageBase::PublishUnavailableDebug(Frame& frame, RenderContext& context, const String& reason)
{
    frame.Debug = PrepareColor(frame, context.Buffers->GBuffer0);
    if (frame.Debug) GPUDevice::Instance->GetMainContext()->Clear(frame.Debug->View(), Color(.35f, 0, .35f, 1));
    if (!WarnedDebugUnavailable)
    {
        LOG(Warning, "{0} debug unavailable: {1}. Purple indicates unavailable data, not a valid rendering.", GetNameTag(), reason);
        WarnedDebugUnavailable = true;
    }
}
GPUTexture* WorldLightingStageBase::PrepareColor(Frame& frame, GPUTexture* input)
{
    if (!input || !input->IsAllocated() || input->IsDepthStencil() || input->ArraySize() != 1)
        return nullptr;
    if (!frame.Color || frame.Color->Width() != input->Width() || frame.Color->Height() != input->Height())
    {
        if (frame.Color)
            RenderTargetPool::Release(frame.Color);
        frame.Color = RenderTargetPool::Get(GPUTextureDescription::New2D(input->Width(), input->Height(), PixelFormat::R16G16B16A16_Float));
    }
    if (!frame.Color || !frame.Color->IsAllocated())
        return nullptr;
    auto* gpu = GPUDevice::Instance->GetMainContext();
    gpu->ResetRenderTarget();
    gpu->ResetSR();
    gpu->ResetUA();
    gpu->SetViewportAndScissors((float)input->Width(), (float)input->Height());
    gpu->SetRenderTarget(frame.Color->View());
    gpu->Draw(input);
    gpu->ResetRenderTarget();
    gpu->ResetSR();
    return frame.Color;
}
const RenderPipelineWorldResources* WorldLightingStageBase::GetOutputWorldResources(const String& name, int view) const
{
    return view >= 0 && view < Frames.Count() && Frames[view] && Frames[view]->Valid ? &Frames[view]->Scene.Resources : nullptr;
}
