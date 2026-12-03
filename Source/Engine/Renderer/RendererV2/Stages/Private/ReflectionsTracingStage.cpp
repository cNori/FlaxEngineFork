// Copyright (c) Wojciech Figat. All rights reserved.

#include "../ReflectionsTracingStage.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/RenderPipelineWorldScene.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "Engine/Engine/Engine.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/Graphics.h"
#include "Engine/Graphics/GPUBuffer.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Graphics/RenderTargetPool.h"
#include "Engine/Graphics/RenderTools.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include "Engine/Serialization/JsonTools.h"
#include "Engine/Graphics/GPUPipelineState.h"
#include "Engine/Renderer/GBufferPass.h"
#include "Engine/Content/Content.h"
#include "Engine/Graphics/Shaders/GPUConstantBuffer.h"

ReflectionsTracingStage::ReflectionsTracingStage(const SpawnParams& params)
    : RenderPipelineStage(params)
{
}

ReflectionsTracingStage::~ReflectionsTracingStage()
{
#if COMPILE_WITH_DEV_ENV
    if (CoverageShader) CoverageShader->Reloading.Unbind<ReflectionsTracingStage, &ReflectionsTracingStage::OnDiagnosticsReloading>(this);
#endif
    SAFE_DELETE_GPU_RESOURCE(MaskState);
    if (Initialized)
        Kernel.Dispose();
    for (auto* frame : Storage)
        ReleaseFrame(frame);
    if (EmptyFallback)
        RenderTargetPool::Release(EmptyFallback);
}

void ReflectionsTracingStage::ReleaseFrame(Frame* frame)
{
    RenderTargetPool::Release(frame->Radiance);
    RenderTargetPool::Release(frame->MissMask);
    RenderTargetPool::Release(frame->History);
    SAFE_DELETE_GPU_RESOURCE(frame->Coverage);
    SAFE_DELETE_GPU_RESOURCE(frame->CoverageRead);
    Delete(frame);
}

void ReflectionsTracingStage::Configure(const String& settings)
{
    if (settings.IsEmpty())
        return;
    JsonTools::Document document;
    document.Parse(StringAnsi(settings).Get());
    if (!document.HasParseError() && document.IsObject())
    {
        GenerateMissMask = JsonTools::GetBool(document, "GenerateMissMask", GenerateMissMask);
    }
}

void ReflectionsTracingStage::Init()
{
    AddInput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("GI.Color"));
    AddInput(TEXT("GBuffer"), RenderGraphResourceType::GBuffer, TEXT("GBuffer.Buffers"));
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("GBuffer.Viewpoint"));
    AddInput(TEXT("Settings"), RenderGraphResourceType::ViewSettings, TEXT("View.Settings"));
    AddInput(TEXT("GI"), RenderGraphResourceType::WorldLighting, TEXT("World.GI"));
    AddInput(TEXT("Generate Miss Mask"), RenderGraphResourceType::Boolean, TEXT("Reflections.GenerateMissMask"));
    AddOutput(TEXT("SSR"), RenderGraphResourceType::RenderTarget, TEXT("SSR.Color"));
    AddOutput(TEXT("Miss Mask"), RenderGraphResourceType::RenderTarget, TEXT("SSR.MissMask"));
}

void ReflectionsTracingStage::OnBeginFrame(RenderPipeline*)
{
    Views.Clear();
    for (int32 i = Storage.Count() - 1; i >= 0; i--)
    {
        if (Storage[i]->TaskID != Guid::Empty && !Storage[i]->Task)
        {
            ReleaseFrame(Storage[i]);
            Storage.RemoveAt(i);
        }
    }
}

StageResult ReflectionsTracingStage::Render(RenderPipeline* pipeline)
{
    if (!pipeline || !GPUDevice::Instance || pipeline->ActiveViewpointIndex < 0)
        return StageResult::Failed;
    auto* input = dynamic_cast<GPUTexture*>(GetInputResource(pipeline, TEXT("Color")));
    auto* buffers = GetInputRenderBuffers(pipeline, TEXT("GBuffer"));
    const auto* viewpoint = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    if (!input || !input->IsAllocated() || input->IsDepthStencil() || input->ArraySize() != 1 || input->Depth() != 1 ||
        !buffers || input->Width() != buffers->GetWidth() || input->Height() != buffers->GetHeight())
        return StageResult::Failed;
    RenderContext context;
    if (!PrepareWorldView(pipeline, viewpoint, buffers, GetInputViewSettings(pipeline, TEXT("Settings")), context))
        return StageResult::Failed;
    struct ListScope
    {
        RenderList* List;
        ~ListScope() { RenderList::ReturnToPool(List); }
    } scope{context.List};

    const int32 index = pipeline->ActiveViewpointIndex;
    const Guid taskID = context.Task ? context.Task->GetID() : Guid::Empty;
    Frame* frame = nullptr;
    for (auto* existing : Storage)
    {
        if (existing->TaskID == taskID && existing->ViewIndex == index)
        {
            frame = existing;
            break;
        }
    }
    if (!frame)
    {
        frame = New<Frame>();
        frame->Task = context.Task;
        frame->TaskID = taskID;
        frame->ViewIndex = index;
        Storage.Add(frame);
    }
    while (Views.Count() <= index)
        Views.Add(nullptr);
    Views[index] = frame;
    frame->Valid = false;
    frame->MaskValid = false;
    RenderTargetPool::Release(frame->Radiance);
    frame->Radiance = nullptr;

    auto& settings = context.List->Settings.ScreenSpaceReflections;
    const bool enabled = settings.Intensity > ZeroTolerance && EnumHasAllFlags(context.View.Flags, ViewFlags::SSR | ViewFlags::Reflections) &&
        !context.View.IsOrthographicProjection() && !context.View.IsOfflinePass && input->Width() >= 4 && input->Height() >= 4;
    const bool generateMask = (bool)GetInputValue(pipeline, TEXT("Generate Miss Mask"), Variant(GenerateMissMask));
    const Int2 traceSize = ScreenSpaceReflectionsRenderer::GetTraceSize(input->Width(), input->Height(), settings.RayTracePassResolution);
    const int32 width = traceSize.X;
    const int32 height = traceSize.Y;
    if (!generateMask || (frame->MissMask && (frame->MissMask->Width() != width || frame->MissMask->Height() != height)))
    {
        RenderTargetPool::Release(frame->MissMask);
        frame->MissMask = nullptr;
    }
    if (generateMask && !frame->MissMask)
        frame->MissMask = RenderTargetPool::Get(GPUTextureDescription::New2D(width, height, PixelFormat::R8G8B8A8_UNorm));
    if (generateMask && !frame->MissMask)
        return StageResult::Failed;
    auto* gpu = GPUDevice::Instance->GetMainContext();
    gpu->ResetRenderTarget();
    gpu->ResetSR();
    gpu->ResetUA();
    if (frame->MissMask)
        gpu->Clear(frame->MissMask->View(), Color(0, 0, 0, 1));

    const auto* world = GetInputWorldResources(pipeline, TEXT("GI"));
    const bool matchingGI = world && world->HasGI && world->Origin == context.View.Origin &&
        world->ViewProjection == viewpoint->View * viewpoint->Projection;
    const bool useDDGI = matchingGI && world->GIReflections;
    const bool resetHistory = frame->UsedDDGIFallback != useDDGI || viewpoint->ResetTemporalHistory || (context.Task && context.Task->IsCameraCut) ||
        frame->LastFrame + 1 < Engine::FrameCount;
    if (frame->History && (!enabled || !settings.TemporalEffect || resetHistory))
    {
        RenderTargetPool::Release(frame->History);
        frame->History = nullptr;
        frame->LastFrame = 0;
        HistoryResets++;
    }
    if (!enabled)
    {
        frame->CoverageValue = Float2(0, (float)(width * height));
        frame->CoverageFrame = Engine::FrameCount;
        frame->CoveragePending = false;
        // A transparent SSR texture preserves the existing DDGI/environment fallback.
        frame->Radiance = RenderTargetPool::Get(GPUTextureDescription::New2D(1, 1, PixelFormat::R16G16B16A16_Float));
        if (!frame->Radiance)
            return StageResult::Failed;
        gpu->Clear(frame->Radiance->View(), Color::Transparent);
        frame->Valid = true;
        frame->MaskValid = generateMask;
        frame->UsedDDGIFallback = false;
        return StageResult::Completed;
    }
    if (!Initialized)
    {
        Initialized = true;
        if (Kernel.Init())
            return StageResult::Failed;
    }
    if (!Kernel.IsReady())
        return StageResult::Skipped;
    if (!EmptyFallback)
        EmptyFallback = RenderTargetPool::Get(GPUTextureDescription::New2D(1, 1, PixelFormat::R11G11B10_Float));
    if (!EmptyFallback)
        return StageResult::Failed;
    gpu->Clear(EmptyFallback->View(), Color::Black);
    GPUTexture* fallback = matchingGI && world->GIReflections ? world->GIReflections : EmptyFallback;

    // Use stock screen tracing; the separate combine stage owns probe/GI fallback.
    settings.TraceMode = ReflectionsTraceMode::ScreenTracing;
    context.List->Setup.UseMotionVectors = viewpoint->MotionVectors;
    frame->Radiance = Kernel.Render(context, fallback->View(), input->View(), frame->History, frame->LastFrame,
        resetHistory);
    gpu->ResetRenderTarget();
    gpu->ResetSR();
    gpu->ResetUA();
    if (!frame->Radiance)
        return StageResult::Skipped;
    frame->Valid = true;
    frame->UsedDDGIFallback = useDDGI;
    frame->MaskValid = generateMask;
    if (frame->MaskValid) { DrawMissMask(frame, context); UpdateCoverage(frame); }
    return StageResult::Completed;
}

namespace
{
GPU_CB_STRUCT(MissMaskData {
    ShaderGBufferData GBuffer;
    float RoughnessThreshold;float FadeOutDistance;Float2 Padding;
});
}
void ReflectionsTracingStage::DrawMissMask(Frame* frame, RenderContext& context)
{
    if (!CoverageShader)
    {
        CoverageShader = Content::LoadAsyncInternal<Shader>(TEXT("Shaders/RendererV2/SSRDiagnostics"));
#if COMPILE_WITH_DEV_ENV
        if (CoverageShader) CoverageShader->Reloading.Bind<ReflectionsTracingStage, &ReflectionsTracingStage::OnDiagnosticsReloading>(this);
#endif
    }
    auto* shader = CoverageShader && CoverageShader->IsLoaded() ? CoverageShader->GPU : nullptr;
    if (!shader || !shader->GetPS("PS_MissMask")) { frame->MaskValid = false; return; }
    if (!MaskState) MaskState = GPUDevice::Instance->CreatePipelineState();
    if (!MaskState->IsValid())
    {
        auto description = GPUPipelineState::Description::DefaultFullscreenTriangle;
        description.PS = shader->GetPS("PS_MissMask");
        if (MaskState->Init(description)) { frame->MaskValid = false; return; }
    }
    auto* cb = shader->GetCB(1);
    if (!cb || cb->GetSize() != sizeof(MissMaskData)) { frame->MaskValid = false; return; }
    MissMaskData data = {};
    GBufferPass::SetInputs(context.View, data.GBuffer);
    data.RoughnessThreshold = context.List->Settings.ScreenSpaceReflections.RoughnessThreshold;
    data.FadeOutDistance = Math::Max(context.List->Settings.ScreenSpaceReflections.FadeOutDistance, 100.0f);
    auto* gpu = GPUDevice::Instance->GetMainContext();
    gpu->UpdateCB(cb, &data);gpu->BindCB(1, cb);
    gpu->BindSR(0, context.Buffers->GBuffer0);gpu->BindSR(1, context.Buffers->GBuffer1);
    gpu->BindSR(2, context.Buffers->GBuffer2);gpu->BindSR(3, context.Buffers->DepthBuffer);
    gpu->BindSR(4, frame->Radiance);
    gpu->SetViewportAndScissors((float)frame->MissMask->Width(), (float)frame->MissMask->Height());
    gpu->SetRenderTarget(frame->MissMask->View());gpu->SetState(MaskState);gpu->DrawFullscreenTriangle();
    gpu->ResetRenderTarget();gpu->ResetSR();gpu->UnBindCB(1);
}

#if COMPILE_WITH_DEV_ENV
void ReflectionsTracingStage::OnDiagnosticsReloading(Asset*)
{
    SAFE_DELETE_GPU_RESOURCE(MaskState);
}
#endif

Float2 ReflectionsTracingStage::GetCoverage(SceneRenderTask* task) const
{
    const Guid id = task ? task->GetID() : Guid::Empty;
    for (auto* frame : Storage)
        if (frame->TaskID == id && frame->CoverageValue.Y >= 0 && Engine::FrameCount <= frame->CoverageFrame + 120)
            return frame->CoverageValue;
    return Float2(-1);
}
void ReflectionsTracingStage::UpdateCoverage(Frame* frame)
{
    if (frame->CoveragePending)
    {
        if (auto* mapped = (const uint32*)frame->CoverageRead->Map(GPUResourceMapMode::Read | GPUResourceMapMode::NoWait))
        {
            frame->CoverageValue = Float2((float)mapped[0], (float)mapped[1]);
            frame->CoverageRead->Unmap();
            frame->CoveragePending = false;
            frame->CoverageFrame = Engine::FrameCount;
        }
    }
    if (frame->CoveragePending || Engine::FrameCount < frame->NextCoverageFrame || !frame->MissMask)
        return;
    if (!CoverageShader)
        CoverageShader = Content::LoadAsyncInternal<Shader>(TEXT("Shaders/RendererV2/SSRDiagnostics"));
    auto* shader = CoverageShader && CoverageShader->IsLoaded() ? CoverageShader->GPU : nullptr;
    if (!shader || !shader->GetCS("CS_MissCoverage"))
        return;
    if (!frame->Coverage)
    {
        frame->Coverage = GPUBuffer::New();
        if (frame->Coverage->Init(GPUBufferDescription::Typed(4, PixelFormat::R32_UInt, true)))
        {
            SAFE_DELETE_GPU_RESOURCE(frame->Coverage);
            return;
        }
    }
    if (!frame->CoverageRead)
        frame->CoverageRead = frame->Coverage->ToStagingReadback();
    if (!frame->CoverageRead)
        return;
    uint32 data[8] = {0, (uint32)frame->MissMask->Width(), (uint32)frame->MissMask->Height(), 0, 0, 0, 0, 0};
    auto* cb = shader->GetCB(0);
    if (!cb || cb->GetSize() != sizeof(data))
        return;
    auto* gpu = GPUDevice::Instance->GetMainContext();
    const uint32 zero[4] = {};
    gpu->ResetRenderTarget();
    gpu->ResetSR();
    gpu->ResetUA();
    gpu->ClearUA(frame->Coverage, zero);
    gpu->UpdateCB(cb, data);
    gpu->BindCB(0, cb);
    gpu->BindSR(0, frame->MissMask);
    gpu->BindUA(0, frame->Coverage->View());
    gpu->Dispatch(shader->GetCS("CS_MissCoverage"), (data[1] + 7) / 8, (data[2] + 7) / 8, 1);
    gpu->ResetUA();
    gpu->ResetSR();
    gpu->CopyBuffer(frame->CoverageRead, frame->Coverage, 16);
    frame->CoveragePending = true;
    frame->NextCoverageFrame = Engine::FrameCount + 8;
}

GPUResource* ReflectionsTracingStage::GetOutputGPUResource(const String& name, int32 view) const
{
    if (view < 0 || view >= Views.Count() || !Views[view] || !Views[view]->Valid)
        return nullptr;
    auto* frame = Views[view];
    return name == TEXT("SSR") ? frame->Radiance : name == TEXT("Miss Mask") && frame->MaskValid ? frame->MissMask : nullptr;
}
