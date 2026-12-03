// Copyright (c) Wojciech Figat. All rights reserved.
#include "../GlobalIlluminationStage.h"
#include "../../RenderPipeline.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/Graphics.h"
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

GlobalIlluminationStage::GlobalIlluminationStage(const SpawnParams& params) : WorldLightingStageBase(params) {}
GlobalIlluminationStage::~GlobalIlluminationStage()
{
    if (KernelInitialized)
        Kernel.Dispose();
}
void GlobalIlluminationStage::Init()
{
    AddWorldInputs(false, true);
    AddInput(TEXT("Surface Atlas"), RenderGraphResourceType::WorldLighting, TEXT("World.SurfaceAtlas"));
    AddInput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("Lighting.Color"));
    AddOutput(TEXT("Debug"), RenderGraphResourceType::RenderTarget, TEXT("GI.Debug"));
    AddOutput(TEXT("GI"), RenderGraphResourceType::WorldLighting, TEXT("World.GI"));
    AddOutput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("GI.Color"));
    AddOutput(TEXT("Irradiance"), RenderGraphResourceType::RenderTarget, TEXT("GI.Irradiance"));
    AddOutput(TEXT("Distance"), RenderGraphResourceType::RenderTarget, TEXT("GI.Distance"));
}
StageResult GlobalIlluminationStage::Render(RenderPipeline* pipeline)
{
    const auto* input = GetInputWorldResources(pipeline, TEXT("Surface Atlas"));
    if (!input)
        return StageResult::Skipped;
    RenderContext context;
    auto* frame = PrepareFrame(pipeline, input, context, false, true);
    if (!frame)
        return StageResult::Failed;
    ListScope scope{context.List};
    auto* inputColor = dynamic_cast<GPUTexture*>(GetInputResource(pipeline, TEXT("Color")));
    if (!inputColor || !inputColor->IsAllocated())
        return StageResult::Failed;
    frame->Output = inputColor;
    const bool showDebug = context.View.Mode == ViewMode::GlobalIllumination;
    if (input->HasSurfaceAtlas && EnumHasAnyFlags(context.View.Flags, ViewFlags::GI) &&
        context.List->Settings.GlobalIllumination.Mode == GlobalIlluminationMode::DDGI)
    {
        if (!KernelInitialized)
        {
            Kernel.Init();
            KernelInitialized = true;
        }
        if (!Kernel.IsSupported())
        {
            if (showDebug) PublishUnavailableDebug(*frame, context, TEXT("the GPU does not support DDGI"));
            frame->Valid = true;
            return StageResult::Completed;
        }
        if (!Kernel.IsReady())
            return StageResult::Skipped;
        auto* color = PrepareColor(*frame, inputColor);
        if (!color)
            return StageResult::Failed;
        frame->Output = color;
        if (Kernel.Render(context, GPUDevice::Instance->GetMainContext(), color->View()))
            return StageResult::Skipped;
        frame->Scene.Resources.HasGI = !DDGIRenderer::Get(context.Buffers, frame->Scene.Resources.GI);
        if (frame->Scene.Resources.HasGI && context.List->Settings.GlobalIllumination.Reflections == ReflectionsMode::DDGI)
        {
            if (!frame->Reflections || frame->Reflections->Width() != color->Width() || frame->Reflections->Height() != color->Height())
            {
                if (frame->Reflections)
                    RenderTargetPool::Release(frame->Reflections);
                frame->Reflections =
                    RenderTargetPool::Get(GPUTextureDescription::New2D(color->Width(), color->Height(), PixelFormat::R11G11B10_Float));
            }
            if (!frame->Reflections)
                return StageResult::Failed;
            if (Kernel.RenderReflections(context, GPUDevice::Instance->GetMainContext(), frame->Reflections->View()))
                return StageResult::Skipped;
            frame->Scene.Resources.GIReflections = frame->Reflections;
        }
    }
    if (showDebug)
    {
        if (frame->Scene.Resources.HasGI) frame->Debug = frame->Output;
        else PublishUnavailableDebug(*frame, context, TEXT("DDGI is disabled, unsupported on this GPU, or has no valid surface atlas"));
    }
    GPUDevice::Instance->GetMainContext()->ResetRenderTarget();
    GPUDevice::Instance->GetMainContext()->ResetSR();
    GPUDevice::Instance->GetMainContext()->ResetUA();
    frame->Valid = true;
    return StageResult::Completed;
}
GPUResource* GlobalIlluminationStage::GetOutputGPUResource(const String& name, int view) const
{
    if (view < 0 || view >= Frames.Count() || !Frames[view] || !Frames[view]->Valid)
        return nullptr;
    const auto* frame = Frames[view];
    if (name == TEXT("Debug")) return frame->Debug;
    if (name == TEXT("Color"))
        return frame->Output;
    const auto& data = frame->Scene.Resources;
    if (data.HasGI && name == TEXT("Irradiance"))
        return data.GI.ProbesIrradiance->GetParent();
    if (data.HasGI && name == TEXT("Distance"))
        return data.GI.ProbesDistance->GetParent();
    return nullptr;
}
