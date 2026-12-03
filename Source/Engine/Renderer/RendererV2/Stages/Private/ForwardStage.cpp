// Copyright (c) Wojciech Figat. All rights reserved.
#include "../ForwardStage.h"
#include "../../RendererTypes/LightEmissionRenderer.h"
#include "../../Proxys/IRenderPipelineGeometryDataProxy.h"
#include "../../RendererTypes/RenderPipelineWorldScene.h"
#include "Engine/Graphics/Graphics.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/RenderPipelineDrawCommands.h"
#include "../../RendererTypes/RenderPipelineGeometrySubmission.h"
#include "../../RendererTypes/RenderPipelineGeometryVisibility.h"
#include "../../RendererTypes/RenderPipelineLightVisibility.h"
#include "../../Proxys/IRenderPipelineMeshDataProxy.h"
#include "../../Proxys/IRenderPipelineLightDataProxy.h"
#include "../../Proxys/IRenderPipelineReflectionProbeDataProxy.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "../../RendererTypes/RenderPipelineShadowData.h"
#include "../../RendererTypes/RPFlaxSpatialData.h"
#include "Engine/Content/Content.h"
#include "Engine/Content/Assets/MaterialBase.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPUPipelineState.h"
#include "Engine/Graphics/Models/Mesh.h"
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Graphics/RenderContext.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Graphics/RenderTargetPool.h"
#include "Engine/Graphics/Shaders/GPUShader.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include "Engine/Renderer/RenderList.h"
#include <cmath>

ForwardStage::ForwardStage(const SpawnParams& params) : RenderPipelineStage(params) {}
ForwardStage::~ForwardStage()
{
#if COMPILE_WITH_DEV_ENV
    if (DistortionShader)
        DistortionShader->Reloading.Unbind<ForwardStage, &ForwardStage::OnShaderReloading>(this);
#endif
    SAFE_DELETE_GPU_RESOURCE(DistortionState);
    for (auto& state : Views)
        if (state.Color)
            RenderTargetPool::Release(state.Color);
}
#if COMPILE_WITH_DEV_ENV
void ForwardStage::OnShaderReloading(Asset* asset)
{
    SAFE_DELETE_GPU_RESOURCE(DistortionState);
}
#endif
void ForwardStage::Init()
{
    AddInput(TEXT("Batches"), RenderGraphResourceType::DrawBatches, TEXT("Forward.Batches"));
    AddInput(TEXT("Visibility"), RenderGraphResourceType::LightVisibility, TEXT("Lights.Visibility"));
    AddInput(TEXT("Sky"), RenderGraphResourceType::CubeTexture, TEXT("Sky.Cubemap"));
    AddInput(TEXT("Particles"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("View.Viewpoint"));
    AddInput(TEXT("GBuffer"), RenderGraphResourceType::GBuffer, TEXT("GBuffer.Buffers"));
    AddInput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("Lighting.Color"));
    AddInput(TEXT("Lights"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
    AddInput(TEXT("World Lighting"),RenderGraphResourceType::WorldLighting,TEXT("Fog.WorldLighting"));
    AddInput(TEXT("Settings"),RenderGraphResourceType::ViewSettings,TEXT("View.Settings"));
    AddInput(TEXT("Shadows"), RenderGraphResourceType::Shadows, TEXT("Shadows.Data"));
    AddInput(TEXT("Probes"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
    AddOutput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("Forward.Color"));
}
void ForwardStage::OnBeginFrame(RenderPipeline* pipeline)
{
    for (auto& state : Views)
        state.Output = nullptr;
}
StageResult ForwardStage::Render(RenderPipeline* pipeline)
{
    DrawnMeshes = 0;
    if (!pipeline || !GPUDevice::Instance)
        return StageResult::Failed;
    const int32 index = pipeline->ActiveViewpointIndex;
    if (index < 0)
        return StageResult::Failed;
    if (index >= Views.Count())
        Views.Resize(index + 1);
    auto& state = Views[index];
    state.Output = nullptr;
    const auto* viewpoint = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    const auto* origin = viewpoint ? dynamic_cast<const RPFlaxTransform*>(viewpoint->Origin) : nullptr;
    auto* buffers = GetInputRenderBuffers(pipeline, TEXT("GBuffer"));
    auto* input = dynamic_cast<GPUTexture*>(GetInputResource(pipeline, TEXT("Color")));
    if (!viewpoint || !origin || !buffers || !buffers->DepthBuffer || !input || !input->IsAllocated() || input->IsDepthStencil() ||
        input->ArraySize() != 1 || input->Depth() != 1 || !EnumHasAnyFlags(input->Flags(), GPUTextureFlags::ShaderResource) ||
        input->Width() != buffers->GetWidth() || input->Height() != buffers->GetHeight())
        return StageResult::Failed;

    const auto* world=GetInputWorldResources(pipeline,TEXT("World Lighting"));
    RenderPipelineWorldScene worldScene;worldScene.Buffers=buffers;if(world)worldScene.Resources=*world;
    RenderContext renderContext;
    if (auto* sky = dynamic_cast<GPUTexture*>(GetInputResource(pipeline, TEXT("Sky")))) worldScene.Sky = sky->ViewArray();
    renderContext.WorldScene=&worldScene;
    renderContext.Task = pipeline->ActiveRenderTask;
    renderContext.Buffers = buffers;
    renderContext.LightVisibility = GetInputLightVisibility(pipeline, TEXT("Visibility"));
    if (renderContext.LightVisibility && (renderContext.LightVisibility->Origin != origin->Value.Translation || renderContext.LightVisibility->ViewProjection != viewpoint->View * viewpoint->Projection)) renderContext.LightVisibility = nullptr;
    renderContext.ForwardShadows = GetInputShadows(pipeline, TEXT("Shadows"));
    if (renderContext.ForwardShadows && (renderContext.ForwardShadows->Origin != origin->Value.Translation ||
                                         renderContext.ForwardShadows->ViewProjection != viewpoint->View * viewpoint->Projection))
        return StageResult::Failed;
    auto* batches = GetInputDrawCommands(pipeline, TEXT("Batches"));
    if (!batches || !batches->Batched || !batches->Forward || batches->Context.Buffers != buffers || batches->Context.View.ViewProjection() != viewpoint->View * viewpoint->Projection) return StageResult::Failed;
    renderContext.List = batches->Context.List;
    // The selection stage owns this list through the entire graph execution.
    renderContext.List->DirectionalLights.Clear();
    renderContext.List->PointLights.Clear();
    renderContext.List->SpotLights.Clear();
    renderContext.List->EnvironmentProbes.Clear();
    DrawnMeshes = batches->Submitted;
    auto& view = renderContext.View;
    view.SetUp(viewpoint->View, viewpoint->Projection);
    view.Origin = origin->Value.Translation;
    view.Position = view.IV.GetTranslation();
    view.WorldPosition = view.Origin + Vector3(view.Position);
    view.Direction = view.IV.GetForward();
    const BoundingFrustum projectionFrustum(viewpoint->Projection);
    view.Near = Math::Abs(projectionFrustum.GetNear().D);
    view.Far = Math::Abs(projectionFrustum.GetFar().D);
    // GI, fog, reflections and motion history require their own graph resources.
    view.Flags = pipeline->ActiveRenderTask ? pipeline->ActiveRenderTask->View.Flags : ViewFlags::DefaultGame;
    if(!world||!world->HasGI)view.Flags&=~ViewFlags::GI;
    view.Mode = ViewMode::Default;
    view.IsOfflinePass = pipeline->ActiveRenderTask && pipeline->ActiveRenderTask->View.IsOfflinePass;
    view.Pass = DrawPass::GBuffer;
    view.PrevViewProjection = view.ViewProjection();
    view.TemporalAAJitter = Float4::Zero;
    view.Prepare(renderContext);
    view.TemporalAAJitter=viewpoint->TemporalJitter;view.PrevViewProjection=viewpoint->PreviousViewProjection;view.PrevOrigin=viewpoint->PreviousOrigin;
    const auto* settings=GetInputViewSettings(pipeline,TEXT("Settings"));renderContext.List->Settings=settings?settings->Settings:Graphics::PostProcessSettings;
    renderContext.List->Fog = world && world->HasFog ? world->Fog : RenderFogData();
    for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Lights")))
        if (auto* light = proxy ? dynamic_cast<IRenderPipelineLightDataProxy*>(proxy->GetSourceProxy()) : nullptr)
            light->AppendLightData(renderContext);
    for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Particles")))
        if (auto* geometry = proxy ? dynamic_cast<IRenderPipelineGeometryDataProxy*>(proxy->GetSourceProxy()) : nullptr)
            geometry->SubmitLighting(renderContext);
    for (auto& light : renderContext.List->DirectionalLights)
        light.HasShadow = false;
    if (EnumHasAnyFlags(view.Flags, ViewFlags::Reflections))
        for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Probes")))
            if (auto* probe = proxy ? dynamic_cast<IRenderPipelineReflectionProbeDataProxy*>(proxy->GetSourceProxy()) : nullptr)
            {
                if (!view.IsOfflinePass)
                    probe->RequestCapture();
                RenderEnvironmentProbeData data;
                if (probe->GetProbeData(renderContext, data))
                    renderContext.List->EnvironmentProbes.Add(data);
            }
    view.Pass = DrawPass::Forward | DrawPass::Distortion;
    auto* list = renderContext.List;
    auto& forward = list->DrawCallsLists[(int32)DrawCallsListType::Forward];
    auto& distortion = list->DrawCallsLists[(int32)DrawCallsListType::Distortion];
    if (forward.IsEmpty() && distortion.IsEmpty())
    {
        state.Output = input;
        return StageResult::Completed;
    }
    if (!distortion.IsEmpty())
    {
        if (!DistortionShader)
        {
            DistortionShader = Content::LoadAsyncInternal<Shader>(TEXT("Shaders/Forward"));
            if (!DistortionShader)
                return StageResult::Failed;
#if COMPILE_WITH_DEV_ENV
            DistortionShader->Reloading.Bind<ForwardStage, &ForwardStage::OnShaderReloading>(this);
#endif
        }
        if (!DistortionShader->IsLoaded())
            return StageResult::Skipped;
        if (!DistortionShader->GPU)
            return StageResult::Failed;
        if (!DistortionState)
            DistortionState = GPUDevice::Instance->CreatePipelineState();
        if (!DistortionState->IsValid())
        {
            auto description = GPUPipelineState::Description::DefaultFullscreenTriangle;
            description.PS = DistortionShader->GPU->GetPS("PS_ApplyDistortion");
            if (!description.PS || DistortionState->Init(description))
                return StageResult::Failed;
        }
    }
    if (!state.Color || state.Color->Width() != input->Width() || state.Color->Height() != input->Height())
    {
        if (state.Color)
            RenderTargetPool::Release(state.Color);
        state.Color = RenderTargetPool::Get(GPUTextureDescription::New2D(input->Width(), input->Height(), PixelFormat::R16G16B16A16_Float));
    }
    if (!state.Color || !state.Color->IsAllocated())
        return StageResult::Failed;
    LightEmissionRenderer::Prepare(*renderContext.List);
    auto* context = GPUDevice::Instance->GetMainContext();
    auto* depth = buffers->DepthBuffer;
    auto* depthView = EnumHasAnyFlags(depth->Flags(), GPUTextureFlags::ReadOnlyDepthView) ? depth->ViewReadOnlyDepth() : depth->View();
    context->ResetRenderTarget();
    context->ResetSR();
    context->SetViewportAndScissors((float)input->Width(), (float)input->Height());
    if (distortion.IsEmpty())
    {
        context->SetRenderTarget(state.Color->View());
        context->Draw(input);
    }
    if (!distortion.IsEmpty())
    {
        auto* vectors = RenderTargetPool::Get(GPUTextureDescription::New2D(input->Width(), input->Height(), PixelFormat::R8G8B8A8_UNorm));
        if (!vectors)
        {
            context->ResetRenderTarget();
            return StageResult::Failed;
        }
        context->ResetRenderTarget();
        context->ResetSR();
        context->Clear(vectors->View(), Color::Transparent);
        context->SetViewportAndScissors(viewpoint->Viewport);
        context->SetRenderTarget(depthView, vectors->View());
        view.Pass = DrawPass::Distortion;
        list->ExecuteDrawCalls(renderContext, DrawCallsListType::Distortion);
        context->ResetRenderTarget();
        context->ResetSR();
        context->SetViewportAndScissors((float)input->Width(), (float)input->Height());
        context->BindSR(0, input);
        context->BindSR(1, vectors);
        context->SetRenderTarget(state.Color->View());
        context->SetState(DistortionState);
        context->DrawFullscreenTriangle();
        context->ResetRenderTarget();
        context->ResetSR();
        RenderTargetPool::Release(vectors);
    }
    if (!forward.IsEmpty())
    {
        view.Pass = DrawPass::Forward;
        context->ResetRenderTarget();
        context->ResetSR();
        context->SetViewportAndScissors(viewpoint->Viewport);
        context->SetRenderTarget(depthView, state.Color->View());
        list->ExecuteDrawCalls(renderContext, DrawCallsListType::Forward, input->View());
    }
    context->ResetRenderTarget();
    context->ResetSR();
    state.Output = state.Color;
    return StageResult::Completed;
}
GPUResource* ForwardStage::GetOutputGPUResource(const String& name, int32 viewpointIndex) const
{
    return name == TEXT("Color") && viewpointIndex >= 0 && viewpointIndex < Views.Count() ? Views[viewpointIndex].Output : nullptr;
}
