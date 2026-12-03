// Copyright (c) Wojciech Figat. All rights reserved.
#include "../ReflectionsStage.h"
#include "../../Proxys/IRenderPipelineReflectionProbeDataProxy.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/RPFlaxSpatialData.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "../../RendererTypes/RenderPipelineWorldResources.h"
#include "Engine/Content/Content.h"
#include "Engine/Core/Collections/Sorting.h"
#include "Engine/Core/Math/OrientedBoundingBox.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPUPipelineState.h"
#include "Engine/Graphics/Models/Mesh.h"
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Graphics/RenderContext.h"
#include "Engine/Graphics/RenderTargetPool.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Graphics/RenderTools.h"
#include "Engine/Graphics/Shaders/GPUConstantBuffer.h"
#include "Engine/Graphics/Shaders/GPUShader.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include "Engine/Renderer/RenderList.h"

namespace
{
GPU_CB_STRUCT(ReflectionData {
    ShaderEnvProbeData Probe;
    Matrix WVP;
    ShaderGBufferData GBuffer;
    Float2 SSRTexelSize;
    Float2 Padding;
});
bool SortReflectionProbes(const RenderEnvironmentProbeData& a, const RenderEnvironmentProbeData& b)
{
    if (a.SortOrder != b.SortOrder)
        return a.SortOrder < b.SortOrder;
    if (a.Radius != b.Radius)
        return a.Radius > b.Radius;
    return a.HashID > b.HashID;
}
} // namespace
ReflectionsStage::ReflectionsStage(const SpawnParams& params) : RenderPipelineStage(params)
{
}
ReflectionsStage::~ReflectionsStage()
{
#if COMPILE_WITH_DEV_ENV
    if (ShaderAsset)
        ShaderAsset->Reloading.Unbind<ReflectionsStage, &ReflectionsStage::OnShaderReloading>(this);
#endif
    ReleaseStates();
    if (EmptySSR)
        RenderTargetPool::Release(EmptySSR);
    for (auto& state : Views)
    {
        if (state.Color)
            RenderTargetPool::Release(state.Color);
        if (state.Reflections)
            RenderTargetPool::Release(state.Reflections);
        if (state.Debug) RenderTargetPool::Release(state.Debug);
    }
}
void ReflectionsStage::Init()
{
    AddInput(TEXT("GBuffer"), RenderGraphResourceType::GBuffer, TEXT("GBuffer.Buffers"));
    AddInput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("Lighting.Color"));
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("View.Viewpoint"));
    AddInput(TEXT("Probes"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
    AddInput(TEXT("GI"), RenderGraphResourceType::WorldLighting, TEXT("World.GI"));
    AddInput(TEXT("Settings"), RenderGraphResourceType::ViewSettings, TEXT("View.Settings"));
    AddInput(TEXT("Generate Debug"), RenderGraphResourceType::Boolean, TEXT("Reflections.GenerateDebug"));
    AddInput(TEXT("SSR"), RenderGraphResourceType::RenderTarget, TEXT("SSR.Color"));
    AddOutput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("Reflections.Color"));
    AddOutput(TEXT("Debug Radiance"), RenderGraphResourceType::RenderTarget, TEXT("Reflections.DebugRadiance"));
    AddOutput(TEXT("Reflections"), RenderGraphResourceType::RenderTarget, TEXT("Reflections.Radiance"));
}
void ReflectionsStage::OnBeginFrame(RenderPipeline* pipeline)
{
    for (auto& state : Views)
    {
        state.Output = nullptr;
        state.Valid = false; state.DebugValid = false;
    }
}
void ReflectionsStage::ReleaseStates()
{
    SAFE_DELETE_GPU_RESOURCE(ProbeState);
    SAFE_DELETE_GPU_RESOURCE(ProbeInsideState);
    SAFE_DELETE_GPU_RESOURCE(CombineState);
    SAFE_DELETE_GPU_RESOURCE(DebugState);
}
#if COMPILE_WITH_DEV_ENV
void ReflectionsStage::OnShaderReloading(Asset* asset)
{
    ReleaseStates();
}
#endif
StageResult ReflectionsStage::PrepareResources()
{
    if (!ShaderAsset)
    {
        ShaderAsset = Content::LoadAsyncInternal<Shader>(TEXT("Shaders/Reflections/Reflections"));
        SphereModel = Content::LoadAsyncInternal<Model>(TEXT("Engine/Models/Sphere"));
        BoxModel = Content::LoadAsyncInternal<Model>(TEXT("Engine/Models/Box"));
        PreIntegratedGF = Content::LoadAsyncInternal<Texture>(TEXT("Engine/Textures/PreIntegratedGF"));
        if (!ShaderAsset || !SphereModel || !BoxModel || !PreIntegratedGF)
            return StageResult::Failed;
#if COMPILE_WITH_DEV_ENV
        ShaderAsset->Reloading.Bind<ReflectionsStage, &ReflectionsStage::OnShaderReloading>(this);
#endif
    }
    if (!ShaderAsset->IsLoaded() || !SphereModel->CanBeRendered() || !BoxModel->CanBeRendered() || !PreIntegratedGF->IsLoaded())
        return StageResult::Skipped;
    auto* shader = ShaderAsset->GPU;
    if (!shader || !shader->GetCB(0) || shader->GetCB(0)->GetSize() != sizeof(ReflectionData))
        return StageResult::Failed;
    if (ProbeState && ProbeInsideState && CombineState && ProbeState->IsValid() && ProbeInsideState->IsValid() && CombineState->IsValid())
        return StageResult::Completed;
    ReleaseStates();
    DepthBounds = GPUDevice::Instance->Limits.HasDepthBounds && GPUDevice::Instance->Limits.HasReadOnlyDepth;
    ProbeState = GPUDevice::Instance->CreatePipelineState();
    ProbeInsideState = GPUDevice::Instance->CreatePipelineState();
    CombineState = GPUDevice::Instance->CreatePipelineState();
    auto description = GPUPipelineState::Description::DefaultNoDepth;
    description.BlendMode = BlendingMode::AlphaBlend;
    description.VS = shader->GetVS("VS_Model");
    description.PS = shader->GetPS("PS_EnvProbe");
    description.CullMode = CullMode::Normal;
    description.DepthEnable = true;
    description.DepthBoundsEnable = DepthBounds;
    if (ProbeState->Init(description))
        return StageResult::Failed;
    description.DepthFunc = ComparisonFunc::Always;
    description.CullMode = CullMode::Inverted;
    if (ProbeInsideState->Init(description))
        return StageResult::Failed;
    description = GPUPipelineState::Description::DefaultFullscreenTriangle;
    description.BlendMode = BlendingMode::Add;
    description.BlendMode.RenderTargetWriteMask = BlendingMode::ColorWrite::RGB;
    description.PS = shader->GetPS("PS_CombinePass");
    if (CombineState->Init(description))
        return StageResult::Failed;
    return StageResult::Completed;
}
StageResult ReflectionsStage::Render(RenderPipeline* pipeline)
{
    ProbeCount = 0;
    if (!pipeline || !GPUDevice::Instance || pipeline->ActiveViewpointIndex < 0)
        return StageResult::Failed;
    const int32 index = pipeline->ActiveViewpointIndex;
    if (index >= Views.Count())
        Views.Resize(index + 1);
    auto& state = Views[index];
    state.Valid = false;
    state.Output = nullptr;
    const auto* viewpoint = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    const auto* origin = viewpoint ? dynamic_cast<const RPFlaxTransform*>(viewpoint->Origin) : nullptr;
    auto* buffers = GetInputRenderBuffers(pipeline, TEXT("GBuffer"));
    auto* input = dynamic_cast<GPUTexture*>(GetInputResource(pipeline, TEXT("Color")));
    auto* ssr = dynamic_cast<GPUTexture*>(GetInputResource(pipeline, TEXT("SSR")));
    const auto validTexture = [](GPUTexture* texture) {
        return texture && texture->IsAllocated() && texture->ArraySize() == 1 && texture->Depth() == 1 && !texture->IsDepthStencil() &&
               EnumHasAnyFlags(texture->Flags(), GPUTextureFlags::ShaderResource);
    };
    if (!viewpoint || !origin || !buffers || !buffers->DepthBuffer || !validTexture(input) || (ssr && !validTexture(ssr)) ||
        input->Width() != buffers->GetWidth() || input->Height() != buffers->GetHeight())
        return StageResult::Failed;
    RenderContext renderContext;
    renderContext.Task = pipeline->ActiveRenderTask;
    renderContext.Buffers = buffers;
    renderContext.List = RenderList::GetFromPool();
    struct ListScope
    {
        RenderList* List;
        ~ListScope()
        {
            RenderList::ReturnToPool(List);
        }
    } listScope{renderContext.List};
    auto& view = renderContext.View;
    view.SetUp(viewpoint->View, viewpoint->Projection);
    view.Origin = origin->Value.Translation;
    view.Position = view.IV.GetTranslation();
    view.WorldPosition = view.Origin + Vector3(view.Position);
    view.Direction = view.IV.GetForward();
    const BoundingFrustum projectionFrustum(viewpoint->Projection);
    view.Near = Math::Abs(projectionFrustum.GetNear().D);
    view.Far = Math::Abs(projectionFrustum.GetFar().D);
    view.Flags = pipeline->ActiveRenderTask ? pipeline->ActiveRenderTask->View.Flags : ViewFlags::DefaultGame;
    view.IsOfflinePass = pipeline->ActiveRenderTask && pipeline->ActiveRenderTask->View.IsOfflinePass;
    view.Pass = DrawPass::GBuffer;
    view.Mode = ViewMode::Default;
    view.PrevViewProjection = view.ViewProjection();
    view.TemporalAAJitter = Float4::Zero;
    view.Prepare(renderContext);
    view.TemporalAAJitter = viewpoint->TemporalJitter;
    view.PrevViewProjection = viewpoint->PreviousViewProjection;
    view.PrevOrigin = viewpoint->PreviousOrigin;
    if (const auto* settings = GetInputViewSettings(pipeline, TEXT("Settings")))
        renderContext.List->Settings = settings->Settings;
    Array<RenderEnvironmentProbeData> probes;
    const bool enabled = EnumHasAnyFlags(view.Flags, ViewFlags::Reflections);
    if (enabled && renderContext.List->Settings.GlobalIllumination.Reflections == ReflectionsMode::EnvironmentProbes)
        for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Probes")))
            if (auto* probe = proxy ? dynamic_cast<IRenderPipelineReflectionProbeDataProxy*>(proxy->GetSourceProxy()) : nullptr)
            {
                if (!view.IsOfflinePass)
                    probe->RequestCapture();
                RenderEnvironmentProbeData data;
                if (probe->GetProbeData(renderContext, data))
                    probes.Add(data);
            }
    const auto* world = GetInputWorldResources(pipeline, TEXT("GI"));
    auto* giReflections = world && world->HasGI ? world->GIReflections : nullptr;
    if (giReflections)
        probes.Clear();
    ProbeCount = probes.Count();
    if (!enabled || !EnumHasAnyFlags(view.Flags, ViewFlags::SSR))
        ssr = nullptr;
    if (!state.Reflections || state.Reflections->Width() != input->Width() || state.Reflections->Height() != input->Height())
    {
        if (state.Reflections)
            RenderTargetPool::Release(state.Reflections);
        state.Reflections =
            RenderTargetPool::Get(GPUTextureDescription::New2D(input->Width(), input->Height(), PixelFormat::R11G11B10_Float));
    }
    if (!state.Reflections || !state.Reflections->IsAllocated())
        return StageResult::Failed;
    auto* context = GPUDevice::Instance->GetMainContext();
    context->ResetRenderTarget();
    context->ResetSR();
    context->Clear(state.Reflections->View(), Color::Black);
    if (!ProbeCount && !ssr && !giReflections)
    {
        state.Output = input;
        state.Valid = true;
        return StageResult::Completed;
    }
    const auto resources = PrepareResources();
    if (resources != StageResult::Completed)
        return resources;
    if (!state.Color || state.Color->Width() != input->Width() || state.Color->Height() != input->Height())
    {
        if (state.Color)
            RenderTargetPool::Release(state.Color);
        state.Color = RenderTargetPool::Get(GPUTextureDescription::New2D(input->Width(), input->Height(), PixelFormat::R16G16B16A16_Float));
    }
    if (!state.Color || !state.Color->IsAllocated())
        return StageResult::Failed;
    if (!EmptySSR)
        EmptySSR = RenderTargetPool::Get(GPUTextureDescription::New2D(1, 1, PixelFormat::R16G16B16A16_Float));
    if (!EmptySSR || !EmptySSR->IsAllocated())
        return StageResult::Failed;
    context->Clear(EmptySSR->View(), Color::Transparent);
    context->SetViewportAndScissors((float)input->Width(), (float)input->Height());
    context->SetRenderTarget(state.Color->View());
    context->Draw(input);
    context->ResetRenderTarget();
    context->ResetSR();
    context->SetViewportAndScissors(viewpoint->Viewport);
    ReflectionData data = {};
    data.GBuffer.ViewInfo = view.ViewInfo;
    data.GBuffer.ScreenSize = view.ScreenSize;
    data.GBuffer.ViewPos = view.Position;
    data.GBuffer.ViewFar = view.Far;
    Matrix::Transpose(view.IV, data.GBuffer.InvViewMatrix);
    Matrix::Transpose(view.IP, data.GBuffer.InvProjectionMatrix);
    data.SSRTexelSize = ssr ? Float2(1.0f / ssr->Width(), 1.0f / ssr->Height()) : Float2::Zero;
    if (giReflections)
    {
        context->SetRenderTarget(state.Reflections->View());
        context->Draw(giReflections);
        context->ResetRenderTarget();
        context->ResetSR();
    }
    const auto depth = buffers->GetReadOnlyDepthBuffer();
    context->BindSR(0, buffers->GBuffer0);
    context->BindSR(1, buffers->GBuffer1);
    context->BindSR(2, buffers->GBuffer2);
    context->BindSR(3, depth.SRV);
    auto* cb = ShaderAsset->GPU->GetCB(0);
    if (ProbeCount)
    {
        Sorting::QuickSort(probes.Get(), probes.Count(), &SortReflectionProbes);
        context->SetRenderTarget(depth.RTV, state.Reflections->View());
        const auto& sphereMesh = SphereModel->LODs[0].Meshes[0];
        const auto& boxMesh = BoxModel->LODs[0].Meshes[0];
        for (const auto& probe : probes)
        {
            Matrix world, wvp;
            bool inside;
            Float2 bounds;
            if (probe.BoxProjection)
            {
                const OrientedBoundingBox box(probe.Radius, Transform(probe.Position, probe.Orientation, probe.Scale));
                RenderTools::ComputeBoxModelDrawMatrix(view, box, world, inside);
                bounds = RenderTools::GetDepthBounds(view, box);
            }
            else
            {
                RenderTools::ComputeSphereModelDrawMatrix(view, probe.Position, probe.Radius, world, inside);
                bounds = RenderTools::GetDepthBounds(view, BoundingSphere(probe.Position, probe.Radius));
            }
            if (DepthBounds)
                context->SetDepthBounds(GPU_DEPTH_RANGE_BOUNDS(bounds.X, bounds.Y));
            Matrix::Multiply(world, view.ViewProjection(), wvp);
            Matrix::Transpose(wvp, data.WVP);
            probe.SetShaderData(data.Probe);
            context->UpdateCB(cb, &data);
            context->BindCB(0, cb);
            context->BindSR(4, probe.Texture);
            context->SetState(inside ? ProbeInsideState : ProbeState);
            (probe.BoxProjection ? boxMesh : sphereMesh).Render(context);
        }
        context->ResetRenderTarget();
        context->UnBindSR(4);
        if (DepthBounds)
            context->SetDepthBounds();
    }
    context->SetRenderTarget(state.Color->View());
    context->UpdateCB(cb, &data);
    context->BindCB(0, cb);
    context->BindSR(5, state.Reflections);
    context->BindSR(6, PreIntegratedGF->GetTexture());
    context->BindSR(7, ssr ? ssr : EmptySSR);
    context->SetState(CombineState);
    context->DrawFullscreenTriangle();
    context->ResetRenderTarget();
    context->ResetSR();
    if ((bool)GetInputValue(pipeline, TEXT("Generate Debug"), Variant(false)))
    {
        if (state.Debug && (state.Debug->Width() != state.Color->Width() || state.Debug->Height() != state.Color->Height()))
        {
            RenderTargetPool::Release(state.Debug); state.Debug = nullptr;
        }
        if (!state.Debug) state.Debug = RenderTargetPool::Get(state.Color->GetDescription());
        if (!DebugState) DebugState = GPUDevice::Instance->CreatePipelineState();
        if (!DebugState->IsValid())
        {
            auto description = GPUPipelineState::Description::DefaultFullscreenTriangle;
            description.PS = ShaderAsset->GPU->GetPS("PS_DebugReflection");
            if (!description.PS || DebugState->Init(description)) return StageResult::Failed;
        }
        if (!state.Debug) return StageResult::Failed;
        context->SetRenderTarget(state.Debug->View());
        context->BindCB(0, cb);
        context->BindSR(0, buffers->GBuffer0); context->BindSR(1, buffers->GBuffer1);
        context->BindSR(2, buffers->GBuffer2); context->BindSR(3, depth.SRV);
        context->BindSR(5, state.Reflections); context->BindSR(7, ssr ? ssr : EmptySSR);
        context->SetState(DebugState); context->DrawFullscreenTriangle();
        context->ResetRenderTarget(); context->ResetSR(); state.DebugValid = true;
    }
    state.Output = state.Color;
    state.Valid = true;
    return StageResult::Completed;
}
GPUResource* ReflectionsStage::GetOutputGPUResource(const String& name, int32 viewpointIndex) const
{
    if (viewpointIndex < 0 || viewpointIndex >= Views.Count() || !Views[viewpointIndex].Valid)
        return nullptr;
    if (name == TEXT("Debug Radiance")) return Views[viewpointIndex].DebugValid ? Views[viewpointIndex].Debug : nullptr;
    return name == TEXT("Color") ? Views[viewpointIndex].Output
           : name == TEXT("Reflections")
               ? Views[viewpointIndex].Reflections
               : nullptr;
}
