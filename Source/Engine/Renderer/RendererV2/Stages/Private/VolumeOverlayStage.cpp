// Copyright (c) Wojciech Figat. All rights reserved.

#include "../VolumeOverlayStage.h"
#include "../../RenderPipeline.h"
#include "../../Volumes/VolumeStack.h"
#include "../../RendererTypes/RenderPipelineWorldScene.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Graphics/RenderTargetPool.h"
#include "Engine/Graphics/Textures/GPUTexture.h"

VolumeOverlayStage::VolumeOverlayStage(const SpawnParams& params)
    : RenderPipelineStage(params)
{
}

void VolumeOverlayStage::Release(Frame* frame)
{
    for (auto* target : frame->Targets)
        if (target)
            RenderTargetPool::Release(target);
    Delete(frame);
}

VolumeOverlayStage::~VolumeOverlayStage()
{
    for (auto* frame : Storage)
        Release(frame);
}

void VolumeOverlayStage::Init()
{
    AddInput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("PostProcessing.Color"));
    AddInput(TEXT("Settings"), RenderGraphResourceType::ViewSettings, TEXT("View.Settings"));
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("GBuffer.Viewpoint"));
    AddInput(TEXT("GBuffer"), RenderGraphResourceType::GBuffer, TEXT("GBuffer.Buffers"));
    AddInput(TEXT("Apply Effects"), RenderGraphResourceType::Boolean, TEXT("VolumeOverlay.ApplyEffects"));
    AddOutput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("VolumeOverlay.Color"));
}

void VolumeOverlayStage::OnBeginFrame(RenderPipeline*)
{
    Views.Clear();
    for (int32 i = Storage.Count() - 1; i >= 0; i--)
    {
        if (Storage[i]->TaskID != Guid::Empty && !Storage[i]->Task)
        {
            Release(Storage[i]);
            Storage.RemoveAt(i);
        }
    }
}

StageResult VolumeOverlayStage::Render(RenderPipeline* pipeline)
{
    if (!pipeline || pipeline->ActiveViewpointIndex < 0)
        return StageResult::Failed;
    auto* input = dynamic_cast<GPUTexture*>(GetInputResource(pipeline, TEXT("Color")));
    const auto* settings = GetInputViewSettings(pipeline, TEXT("Settings"));
    if (!input || !input->IsAllocated() || input->ArraySize() != 1 || input->IsDepthStencil())
        return StageResult::Failed;

    const int32 index = pipeline->ActiveViewpointIndex;
    const auto taskID = pipeline->ActiveRenderTask ? pipeline->ActiveRenderTask->GetID() : Guid::Empty;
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
        frame->Task = pipeline->ActiveRenderTask;
        frame->TaskID = taskID;
        frame->ViewIndex = index;
        Storage.Add(frame);
    }
    while (Views.Count() <= index)
        Views.Add(nullptr);
    Views[index] = frame;
    frame->Output = input;

    if (!(bool)GetInputValue(pipeline, TEXT("Apply Effects"), Variant(true)) || !settings || !settings->Stack || (pipeline->ActiveRenderTask && pipeline->ActiveRenderTask->View.Mode == ViewMode::NoPostFx))
        return StageResult::Completed;
    const auto effects = settings->Stack->GetImageEffects(VolumeEffectLocation::Overlay);
    if (effects.IsEmpty())
        return StageResult::Completed;

    RenderContext view;
    if (!PrepareWorldView(pipeline, GetInputViewpoint(pipeline, TEXT("Viewpoint")), GetInputRenderBuffers(pipeline, TEXT("GBuffer")), settings, view))
    {
        view.Task = pipeline->ActiveRenderTask;
        view.Buffers = GetInputRenderBuffers(pipeline, TEXT("GBuffer"));
        view.List = RenderList::GetFromPool();
        if (view.Task)
            view.View = view.Task->View;
        view.List->Settings = settings->Settings;
    }
    // Image callbacks never collect, sort or submit scene geometry.
    view.View.Pass = DrawPass::None;
    auto* gpu = GPUDevice::Instance->GetMainContext();
    int32 targetIndex = 0;
    for (auto* effect : effects)
    {
        auto*& output = frame->Targets[targetIndex];
        if (output && (output->Width() != input->Width() || output->Height() != input->Height() || output->Format() != input->Format()))
        {
            RenderTargetPool::Release(output);
            output = nullptr;
        }
        if (!output)
            output = RenderTargetPool::Get(GPUTextureDescription::New2D(input->Width(), input->Height(), input->Format()));
        if (!output)
        {
            RenderList::ReturnToPool(view.List);
            return StageResult::Failed;
        }
        gpu->ResetRenderTarget();
        gpu->ResetSR();
        gpu->ResetUA();
        gpu->SetViewportAndScissors((float)input->Width(), (float)input->Height());
        effect->Render(gpu, view, frame->Output, output);
        frame->Output = output;
        targetIndex ^= 1;
    }
    gpu->ResetRenderTarget();
    gpu->ResetSR();
    gpu->ResetUA();
    RenderList::ReturnToPool(view.List);
    return StageResult::Completed;
}

GPUResource* VolumeOverlayStage::GetOutputGPUResource(const String& name, int32 view) const
{
    return name == TEXT("Color") && view >= 0 && view < Views.Count() && Views[view] ? Views[view]->Output : nullptr;
}
