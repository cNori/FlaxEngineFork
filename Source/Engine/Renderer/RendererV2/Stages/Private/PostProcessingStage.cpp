// Copyright (c) Wojciech Figat. All rights reserved.
#include "../PostProcessingStage.h"
#include "../../RenderPipeline.h"
#include "../../Volumes/VolumeStack.h"
#include "../../RendererTypes/RenderPipelineWorldScene.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "Engine/Engine/Engine.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPULimits.h"
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Graphics/RenderTargetPool.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
namespace
{
struct PostProcessListScope
{
    RenderList* List;
    ~PostProcessListScope() { RenderList::ReturnToPool(List); }
};
}
PostProcessingStage::PostProcessingStage(const SpawnParams& params) : RenderPipelineStage(params) {}
PostProcessingStage::~PostProcessingStage()
{
    if (Initialized)
    {
        Composite.Dispose(); Exposure.Dispose(); ColorGrading.Dispose(); DepthOfField.Dispose(); MotionBlur.Dispose();
    }
    for (auto* frame : Storage) ReleaseFrame(frame);
}
void PostProcessingStage::ReleaseFrame(Frame* frame)
{
    for (auto* target : frame->Targets) if (target) RenderTargetPool::Release(target);
    Delete(frame);
}
void PostProcessingStage::Init()
{
    AddInput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("AntiAliasing.Color"));
    AddInput(TEXT("GBuffer"), RenderGraphResourceType::GBuffer, TEXT("GBuffer.Buffers"));
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("GBuffer.Viewpoint"));
    AddInput(TEXT("Settings"), RenderGraphResourceType::ViewSettings, TEXT("View.Settings"));
    AddInput(TEXT("Apply Effects"), RenderGraphResourceType::Boolean, TEXT("PostProcessing.ApplyEffects"));
    AddOutput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("PostProcessing.Color"));
    AddOutput(TEXT("Scene Color"), RenderGraphResourceType::RenderTarget, TEXT("PostProcessing.SceneColor"));
    AddOutput(TEXT("GBuffer"), RenderGraphResourceType::GBuffer, TEXT("PostProcessing.GBuffer"));
    AddOutput(TEXT("Depth"), RenderGraphResourceType::RenderTarget, TEXT("PostProcessing.Depth"));
    AddOutput(TEXT("Motion Vectors"), RenderGraphResourceType::RenderTarget, TEXT("PostProcessing.MotionVectors"));
}
void PostProcessingStage::OnBeginFrame(RenderPipeline*)
{
    Views.Clear();
    for (int32 i = Storage.Count() - 1; i >= 0; i--)
        if (Storage[i]->TaskID != Guid::Empty && !Storage[i]->Task)
        {
            ReleaseFrame(Storage[i]); Storage.RemoveAt(i);
        }
}
StageResult PostProcessingStage::Render(RenderPipeline* pipeline)
{
    if (!pipeline || !GPUDevice::Instance || pipeline->ActiveViewpointIndex < 0) return StageResult::Failed;
    auto* input = dynamic_cast<GPUTexture*>(GetInputResource(pipeline, TEXT("Color")));
    auto* buffers = GetInputRenderBuffers(pipeline, TEXT("GBuffer"));
    const auto* viewpoint = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    if (!input || !input->IsAllocated() || input->IsDepthStencil() || input->ArraySize() != 1 || input->Depth() != 1 ||
        !buffers || input->Width() != buffers->GetWidth() || input->Height() != buffers->GetHeight()) return StageResult::Failed;
    RenderContext context;
    if (!PrepareWorldView(pipeline, viewpoint, buffers, GetInputViewSettings(pipeline, TEXT("Settings")), context)) return StageResult::Failed;
    PostProcessListScope scope{context.List};
    const int index = pipeline->ActiveViewpointIndex;
    const Guid taskID = context.Task ? context.Task->GetID() : Guid::Empty;
    Frame* frame = nullptr;
    for (auto* item : Storage) if (item->TaskID == taskID && item->ViewIndex == index) { frame = item; break; }
    if (!frame)
    {
        frame = New<Frame>(); frame->Task = context.Task; frame->TaskID = taskID; frame->ViewIndex = index; Storage.Add(frame);
    }
    while (index >= Views.Count()) Views.Add(nullptr);
    Views[index] = frame;
    frame->Output = nullptr; frame->SceneColor = input; frame->Buffers = buffers;
    const bool apply = (bool)GetInputValue(pipeline, TEXT("Apply Effects"), Variant(true)) &&
                       (!context.Task || context.Task->View.Mode != ViewMode::NoPostFx);
    if (!apply)
    {
        buffers->LastEyeAdaptationTime = 0;
        frame->Applied = false; frame->Output = input;
        return StageResult::Completed;
    }
    if (!Initialized)
    {
        Initialized = true;
        // Evaluate every initializer so partially loaded stages remain safe to dispose.
        bool failed = Composite.Init(); failed |= Exposure.Init(); failed |= ColorGrading.Init();
        failed |= DepthOfField.Init(); failed |= MotionBlur.Init();
        if (failed) return StageResult::Failed;
    }
    if (!Composite.IsReady() || !Exposure.IsReady() || !ColorGrading.IsReady() || !DepthOfField.IsReady() || !MotionBlur.IsReady())
        return StageResult::Skipped;
    auto flags = GPUTextureFlags::ShaderResource | GPUTextureFlags::RenderTarget;
    if (GPUDevice::Instance->Limits.HasCompute && EnumHasAllFlags(GPUDevice::Instance->GetFormatFeatures(PixelFormat::R16G16B16A16_Float).Support,
        FormatSupport::UnorderedAccessReadOnly | FormatSupport::UnorderedAccessWriteOnly)) flags |= GPUTextureFlags::UnorderedAccess;
    bool resized = false;
    for (auto*& target : frame->Targets)
    {
        if (target && (target->Width() != input->Width() || target->Height() != input->Height()))
        {
            RenderTargetPool::Release(target); target = nullptr;
        }
        if (!target)
        {
            target = RenderTargetPool::Get(GPUTextureDescription::New2D(input->Width(), input->Height(), PixelFormat::R16G16B16A16_Float,
                flags));
            resized = true;
        }
        if (!target || !target->IsAllocated()) return StageResult::Failed;
    }
    if (!frame->Applied || resized || frame->LastFrame + 1 < Engine::FrameCount) buffers->LastEyeAdaptationTime = 0;
    if (!viewpoint->MotionVectors || !buffers->MotionVectors || !buffers->MotionVectors->IsAllocated())
        context.View.Flags &= ~ViewFlags::MotionBlur;
    auto* gpu = GPUDevice::Instance->GetMainContext();
    gpu->ResetRenderTarget(); gpu->ResetSR(); gpu->ResetUA();
    gpu->SetViewportAndScissors((float)input->Width(), (float)input->Height());
    GPUTexture* color = frame->Targets[0]; GPUTexture* temporary = frame->Targets[1];
    gpu->Draw(color, input);
    const auto* resolved = GetInputViewSettings(pipeline, TEXT("Settings"));
    const auto imageEffects = [&](VolumeEffectLocation location) {
        if (!resolved || !resolved->Stack) return;
        const auto pass = context.View.Pass; context.View.Pass = DrawPass::None;
        for (auto* effect : resolved->Stack->GetImageEffects(location))
        {
            gpu->ResetRenderTarget(); gpu->ResetSR(); gpu->ResetUA();
            gpu->SetViewportAndScissors((float)input->Width(), (float)input->Height());
            effect->Render(gpu, context, color, temporary); Swap(color, temporary);
        }
        gpu->ResetRenderTarget(); gpu->ResetSR(); gpu->ResetUA(); context.View.Pass = pass;
    };
    imageEffects(VolumeEffectLocation::BeforePostProcessing);
    context.List->RunMaterialPostFxPass(gpu, context, MaterialPostFxLocation::BeforePostProcessingPass, color, temporary);
    DepthOfField.Render(context, color, temporary);
    MotionBlur.Render(context, color, temporary);
    auto* lut = ColorGrading.RenderLUT(context);
    Exposure.Render(context, color);
    Composite.Render(context, color, temporary->View(), Viewport(temporary->Size()), lut);
    Swap(color, temporary);
    gpu->ResetRenderTarget(); gpu->ResetSR(); gpu->ResetUA();
    context.List->RunMaterialPostFxPass(gpu, context, MaterialPostFxLocation::AfterPostProcessingPass, color, temporary);
    context.List->RunMaterialPostFxPass(gpu, context, MaterialPostFxLocation::AfterCustomPostEffects, color, temporary);
    context.List->RunMaterialPostFxPass(gpu, context, MaterialPostFxLocation::AfterAntiAliasingPass, color, temporary);
    gpu->ResetRenderTarget(); gpu->ResetSR(); gpu->ResetUA();
    imageEffects(VolumeEffectLocation::AfterPostProcessing);
    frame->Output = color; frame->Applied = true; frame->LastFrame = Engine::FrameCount;
    return StageResult::Completed;
}
GPUResource* PostProcessingStage::GetOutputGPUResource(const String& name, int32 view) const
{
    if (view < 0 || view >= Views.Count() || !Views[view] || !Views[view]->Output) return nullptr;
    const auto* frame = Views[view];
    if (name == TEXT("Color")) return frame->Output;
    if (name == TEXT("Scene Color")) return frame->SceneColor;
    if (name == TEXT("Depth")) return frame->Buffers->DepthBuffer;
    if (name == TEXT("Motion Vectors")) return frame->Buffers->MotionVectors->IsAllocated() ? frame->Buffers->MotionVectors : nullptr;
    return nullptr;
}
RenderBuffers* PostProcessingStage::GetOutputRenderBuffers(const String& name, int32 view) const
{
    return name == TEXT("GBuffer") && view >= 0 && view < Views.Count() && Views[view] && Views[view]->Output ? Views[view]->Buffers : nullptr;
}
