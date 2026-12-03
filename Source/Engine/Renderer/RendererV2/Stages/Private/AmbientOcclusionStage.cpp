// Copyright (c) Wojciech Figat. All rights reserved.
#include "../AmbientOcclusionStage.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/RenderPipelineWorldScene.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/RenderBuffers.h"

AmbientOcclusionStage::AmbientOcclusionStage(const SpawnParams& params) : RenderPipelineStage(params) {}
AmbientOcclusionStage::~AmbientOcclusionStage()
{
    if (Initialized) Kernel.Dispose();
}
void AmbientOcclusionStage::Init()
{
    AddInput(TEXT("GBuffer"), RenderGraphResourceType::GBuffer, TEXT("GBuffer.Buffers"));
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("View.Viewpoint"));
    AddInput(TEXT("Settings"), RenderGraphResourceType::ViewSettings, TEXT("View.Settings"));
    AddOutput(TEXT("GBuffer"), RenderGraphResourceType::GBuffer, TEXT("AO.GBuffer"));
}
void AmbientOcclusionStage::OnBeginFrame(RenderPipeline*)
{
    Views.Clear(); AppliedViews = 0;
}
StageResult AmbientOcclusionStage::Render(RenderPipeline* pipeline)
{
    if (!pipeline || !GPUDevice::Instance || pipeline->ActiveViewpointIndex < 0) return StageResult::Failed;
    auto* buffers = GetInputRenderBuffers(pipeline, TEXT("GBuffer"));
    const auto* viewpoint = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    RenderContext context;
    if (!buffers || !buffers->GBuffer0 || !buffers->GBuffer1 || !buffers->DepthBuffer ||
        !PrepareWorldView(pipeline, viewpoint, buffers, GetInputViewSettings(pipeline, TEXT("Settings")), context))
        return StageResult::Failed;
    struct Scope { RenderList* List; ~Scope() { RenderList::ReturnToPool(List); } } scope{context.List};
    const int index = pipeline->ActiveViewpointIndex;
    while (Views.Count() <= index) Views.Add(nullptr);
    Views[index] = buffers;
    // Disabled, unsupported and loading effects preserve the scene attachment.
    if (!context.List->Settings.AmbientOcclusion.Enabled || EnumHasNoneFlags(context.View.Flags, ViewFlags::AO) ||
        context.View.IsOrthographicProjection() || Math::Min(buffers->GetWidth(), buffers->GetHeight()) < 16 ||
        GPUDevice::Instance->Limits.MaximumTexture2DArraySize < 4)
        return StageResult::Completed;
    if (!Initialized)
    {
        Initialized = true;
        if (Kernel.Init()) return StageResult::Failed;
    }
    if (!Kernel.IsReady()) return StageResult::Completed;
    Kernel.Render(context);
    auto* gpu = GPUDevice::Instance->GetMainContext();
    gpu->ResetRenderTarget(); gpu->ResetSR(); gpu->ResetUA();
    AppliedViews++;
    return StageResult::Completed;
}
RenderBuffers* AmbientOcclusionStage::GetOutputRenderBuffers(const String& name, int32 view) const
{
    return name == TEXT("GBuffer") && view >= 0 && view < Views.Count() ? Views[view] : nullptr;
}
