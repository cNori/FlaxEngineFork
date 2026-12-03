// Copyright (c) Wojciech Figat. All rights reserved.
#include "../OverlayStage.h"
#include "../../RenderPipeline.h"
#include "../../Proxys/IRenderPipelineLightDataProxy.h"
#include "Engine/Engine/Engine.h"
#include "../../RendererTypes/RenderPipelineWorldScene.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Graphics/RenderTargetPool.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include "Engine/Debug/DebugDraw.h"
#include "Engine/Core/Collections/Sorting.h"
OverlayStage::OverlayStage(const SpawnParams& params) : RenderPipelineStage(params) {}
OverlayStage::~OverlayStage()
{
    for (auto& frame : Frames) for (auto* target : frame.Targets) if (target) RenderTargetPool::Release(target);
}
void OverlayStage::Init()
{
    AddInput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("Scene.Color"));
    AddInput(TEXT("GBuffer"), RenderGraphResourceType::GBuffer, TEXT("GBuffer.Buffers"));
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("View.Viewpoint"));
    AddInput(TEXT("Settings"), RenderGraphResourceType::ViewSettings, TEXT("View.Settings"));
    AddOutput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("Overlay.Color"));
}
void OverlayStage::OnBeginFrame(RenderPipeline*) { for (auto& frame : Frames) frame.Output = nullptr; }
StageResult OverlayStage::Render(RenderPipeline* pipeline)
{
    if (!pipeline || pipeline->ActiveViewpointIndex < 0) return StageResult::Failed;
    const auto index = pipeline->ActiveViewpointIndex;
    if (index >= Frames.Count()) Frames.Resize(index + 1);
    auto& frame = Frames[index]; frame.Output = nullptr;
    auto* input = dynamic_cast<GPUTexture*>(GetInputResource(pipeline, TEXT("Color")));
    const auto* viewpoint = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    RenderContext view;
    if (!input || !input->IsAllocated() || input->IsDepthStencil() || !PrepareWorldView(pipeline, viewpoint, GetInputRenderBuffers(pipeline, TEXT("GBuffer")), GetInputViewSettings(pipeline, TEXT("Settings")), view)) return StageResult::Failed;
    struct Scope { RenderList* List; ~Scope() { RenderList::ReturnToPool(List); } } scope{view.List};
    // Keep utility render calls made by drawing providers in this dispatched view.
    struct TaskViewScope
    {
        SceneRenderTask* Task; RenderBuffers* Buffers; RenderView View;
        TaskViewScope(RenderContext& context) : Task(context.Task), Buffers(Task ? Task->Buffers : nullptr), View(Task ? Task->View : RenderView())
        { if (Task) { Task->Buffers = context.Buffers; Task->View = context.View; } }
        ~TaskViewScope() { if (Task) { Task->Buffers = Buffers; Task->View = View; } }
    } taskScope(view);
    view.View.IsTaaResolved = viewpoint->TemporalAA;
    frame.Output = input;
    auto* gpu = GPUDevice::Instance->GetMainContext();
    const auto target = [&](GPUTexture* current) -> GPUTexture*
    {
        const int slot = current == frame.Targets[0] ? 1 : 0;
        auto*& texture = frame.Targets[slot];
        if (texture && (texture->Width() != input->Width() || texture->Height() != input->Height() || texture->Format() != input->Format())) { RenderTargetPool::Release(texture); texture = nullptr; }
        if (!texture) texture = RenderTargetPool::Get(GPUTextureDescription::New2D(input->Width(), input->Height(), input->Format()));
        return texture;
    };
    Array<PostProcessEffect*> providers;
    const auto collect = [&](const Array<PostProcessEffect*>& effects)
    {
        for (auto* effect : effects)
            if (effect && effect->PipelineCategory == GetCategory() && effect->CanRender(view) && !providers.Contains(effect)) providers.Add(effect);
    };
    if (view.Task)
    {
        collect(view.Task->CustomPostFx);
        if (view.Task->AllowGlobalCustomPostFx) collect(SceneRenderTask::GlobalCustomPostFx);
    }
    if (providers.HasItems()) Sorting::QuickSort(providers.Get(), providers.Count(), +[](PostProcessEffect* const& a, PostProcessEffect* const& b) { return a->Order < b->Order; });
    if (GetCategory() == RenderPipelineOverlayCategory::Gizmos && view.Task)
    {
        view.View.Pass = DrawPass::GBuffer | DrawPass::Forward;
        view.Task->CollectDrawCalls(view);
        if (view.List->DrawCalls.Count() != 0)
        {
            auto* output = target(input); if (!output) return StageResult::Failed;
            gpu->ResetRenderTarget(); gpu->ResetSR(); gpu->Draw(output, input);
            gpu->SetViewportAndScissors(viewpoint->Viewport); gpu->SetRenderTarget(view.Buffers->DepthBuffer->View(), output->View());
            for (auto type : {DrawCallsListType::GBuffer, DrawCallsListType::GBufferNoDecals, DrawCallsListType::Forward})
            {
                view.View.Pass = type == DrawCallsListType::Forward ? DrawPass::Forward : DrawPass::GBuffer;
                view.List->SortDrawCalls(view, type == DrawCallsListType::Forward, type); view.List->ExecuteDrawCalls(view, type);
            }
            gpu->ResetRenderTarget(); frame.Output = output;
        }
    }
    for (auto* provider : providers)
    {
        gpu->ResetRenderTarget(); gpu->ResetSR(); gpu->SetViewportAndScissors(viewpoint->Viewport);
        provider->PreRender(gpu, view);
        if (provider->UseSingleTarget)
        {
            if (frame.Output == input)
            {
                auto* output = target(input); if (!output) return StageResult::Failed;
                gpu->Draw(output, input); frame.Output = output;
            }
            provider->Render(gpu, view, frame.Output, nullptr);
        }
        else
        {
            auto* output = target(frame.Output); if (!output) return StageResult::Failed;
            provider->Render(gpu, view, frame.Output, output); frame.Output = output;
        }
        gpu->ResetRenderTarget(); gpu->ResetSR();
    }
    return StageResult::Completed;
}
GPUResource* OverlayStage::GetOutputGPUResource(const String& name, int32 view) const
{
    return name == TEXT("Color") && view >= 0 && view < Frames.Count() ? Frames[view].Output : nullptr;
}
