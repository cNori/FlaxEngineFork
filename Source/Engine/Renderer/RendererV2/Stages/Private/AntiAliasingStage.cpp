// Copyright (c) Wojciech Figat. All rights reserved.
#include "../AntiAliasingStage.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/RenderPipelineWorldScene.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Graphics/RenderTargetPool.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
namespace
{
struct ListScope
{
    RenderList* List;
    ~ListScope()
    {
        if (List)
            RenderList::ReturnToPool(List);
    }
};
} // namespace
AntiAliasingStage::AntiAliasingStage(const SpawnParams& params) : RenderPipelineStage(params) {}
AntiAliasingStage::~AntiAliasingStage()
{
    if (Initialized)
    {
        FXAA.Dispose();
        SMAA.Dispose();
        TAA.Dispose();
    }
    for (auto* frame : Storage)
        ReleaseFrame(frame);
}
void AntiAliasingStage::ReleaseFrame(Frame* frame)
{
    if (frame->Color)
        RenderTargetPool::Release(frame->Color);
    Delete(frame);
}
void AntiAliasingStage::Init()
{
    AddInput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("Forward.Color"));
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("GBuffer.Viewpoint"));
    AddInput(TEXT("GBuffer"), RenderGraphResourceType::GBuffer, TEXT("GBuffer.Buffers"));
    AddInput(TEXT("Settings"), RenderGraphResourceType::ViewSettings, TEXT("View.Settings"));
    AddInput(TEXT("Apply AA"), RenderGraphResourceType::Boolean, TEXT("AntiAliasing.Apply"));
    AddOutput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("AntiAliasing.Color"));
}
void AntiAliasingStage::OnBeginFrame(RenderPipeline* pipeline)
{
    Views.Clear();
    for (int i = Storage.Count() - 1; i >= 0; i--)
        if (Storage[i]->TaskID != Guid::Empty && !Storage[i]->Task)
        {
            ReleaseFrame(Storage[i]);
            Storage.RemoveAt(i);
        }
}
StageResult AntiAliasingStage::Render(RenderPipeline* pipeline)
{
    if (!pipeline || !GPUDevice::Instance || pipeline->ActiveViewpointIndex < 0)
        return StageResult::Failed;
    const auto* viewpoint = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    auto* buffers = GetInputRenderBuffers(pipeline, TEXT("GBuffer"));
    auto* input = dynamic_cast<GPUTexture*>(GetInputResource(pipeline, TEXT("Color")));
    if (!input || !input->IsAllocated() || input->Depth() != 1 || input->ArraySize() != 1 || input->IsDepthStencil())
        return StageResult::Failed;
    RenderContext context;
    if (!PrepareWorldView(pipeline, viewpoint, buffers, GetInputViewSettings(pipeline, TEXT("Settings")), context))
        return StageResult::Failed;
    ListScope scope{context.List};
    const int index = pipeline->ActiveViewpointIndex;
    const Guid taskID = context.Task ? context.Task->GetID() : Guid::Empty;
    Frame* frame = nullptr;
    for (auto* item : Storage)
        if (item->TaskID == taskID && item->ViewIndex == index)
        {
            frame = item;
            break;
        }
    if (!frame)
    {
        frame = New<Frame>();
        frame->Task = context.Task;
        frame->TaskID = taskID;
        frame->ViewIndex = index;
        Storage.Add(frame);
    }
    while (index >= Views.Count())
        Views.Add(nullptr);
    Views[index] = frame;
    frame->Valid = false;
    frame->Output = nullptr;
    auto mode = context.List->Settings.AntiAliasing.Mode;
    if (!(bool)GetInputValue(pipeline, TEXT("Apply AA"), Variant(true)) || EnumHasNoneFlags(context.View.Flags, ViewFlags::AntiAliasing) || context.View.IsOfflinePass || context.View.IsSingleFrame)
        mode = AntialiasingMode::None;
    ActiveMode = mode;
    if (mode != AntialiasingMode::TemporalAntialiasing || viewpoint->ResetTemporalHistory || frame->LastMode != mode)
    {
        if (buffers->TemporalAA)
        {
            RenderTargetPool::Release(buffers->TemporalAA);
            buffers->TemporalAA = nullptr;
            HistoryResets++;
        }
        buffers->LastFrameTemporalAA = 0;
    }
    frame->LastMode = mode;
    if (mode == AntialiasingMode::None)
    {
        frame->Output = input;
        frame->Valid = true;
        return StageResult::Completed;
    }
    if (!Initialized)
    {
        Initialized = true;
        if (FXAA.Init() || SMAA.Init() || TAA.Init())
            return StageResult::Failed;
    }
    RendererPassBase* renderer = nullptr;
    switch (mode)
    {
    case AntialiasingMode::FastApproximateAntialiasing:
        renderer = &FXAA;
        break;
    case AntialiasingMode::SubpixelMorphologicalAntialiasing:
        renderer = &SMAA;
        break;
    case AntialiasingMode::TemporalAntialiasing:
        renderer = &TAA;
        break;
    default:
        return StageResult::Failed;
    }
    if (mode == AntialiasingMode::TemporalAntialiasing && (!viewpoint->TemporalAA || !buffers->MotionVectors->IsAllocated()))
    {
        LOG(Warning, "TAA requires GBuffer Settings and its prepared Viewpoint output.");
        return StageResult::Failed;
    }
    if (!renderer->IsReady())
        return StageResult::Skipped;
    if (!frame->Color || frame->Color->Width() != input->Width() || frame->Color->Height() != input->Height() ||
        frame->Color->Format() != input->Format())
    {
        if (frame->Color)
            RenderTargetPool::Release(frame->Color);
        frame->Color = RenderTargetPool::Get(GPUTextureDescription::New2D(input->Width(), input->Height(), input->Format()));
    }
    if (!frame->Color)
        return StageResult::Failed;
    auto* gpu = GPUDevice::Instance->GetMainContext();
    gpu->ResetRenderTarget();
    gpu->ResetSR();
    gpu->SetViewportAndScissors((float)input->Width(), (float)input->Height());
    switch (mode)
    {
    case AntialiasingMode::FastApproximateAntialiasing:
        FXAA.Render(context, input, frame->Color->View());
        break;
    case AntialiasingMode::SubpixelMorphologicalAntialiasing:
        SMAA.Render(context, input, frame->Color->View());
        break;
    case AntialiasingMode::TemporalAntialiasing:
        TAA.Render(context, input, frame->Color, true);
        break;
    default:
        break;
    }
    gpu->ResetRenderTarget();
    gpu->ResetSR();
    gpu->ResetUA();
    frame->Output = frame->Color;
    frame->Valid = true;
    return StageResult::Completed;
}
GPUResource* AntiAliasingStage::GetOutputGPUResource(const String& name, int32 view) const
{
    return name == TEXT("Color") && view >= 0 && view < Views.Count() && Views[view] && Views[view]->Valid ? Views[view]->Output : nullptr;
}
