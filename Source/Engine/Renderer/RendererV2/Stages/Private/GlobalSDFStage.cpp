// Copyright (c) Wojciech Figat. All rights reserved.
#include "../GlobalSDFStage.h"
#include "Engine/Core/Config/GraphicsSettings.h"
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

GlobalSDFStage::GlobalSDFStage(const SpawnParams& params) : WorldLightingStageBase(params) {}
GlobalSDFStage::~GlobalSDFStage()
{
    if (KernelInitialized)
        Kernel.Dispose();
}
void GlobalSDFStage::Init()
{
    AddWorldInputs(true, false);
    AddOutput(TEXT("Debug"), RenderGraphResourceType::RenderTarget, TEXT("World.SDFDebug"));
    AddOutput(TEXT("SDF"), RenderGraphResourceType::WorldLighting, TEXT("World.SDF"));
    AddOutput(TEXT("Volume"), RenderGraphResourceType::VolumeTexture, TEXT("World.SDFVolume"));
    AddOutput(TEXT("Mip Volume"), RenderGraphResourceType::VolumeTexture, TEXT("World.SDFMip"));
}
StageResult GlobalSDFStage::Render(RenderPipeline* pipeline)
{
    RenderContext context;
    auto* frame = PrepareFrame(pipeline, nullptr, context, true, false);
    if (!frame)
        return StageResult::Failed;
    ListScope scope{context.List};
    MissingSDF = frame->Scene.MissingSDF;
    const bool showDebug = context.View.Mode == ViewMode::GlobalSDF || context.View.Mode == ViewMode::GlobalSDFOverdraw;
    const bool forceSDF = showDebug || context.View.Mode == ViewMode::GlobalSurfaceAtlas;
    if (!forceSDF && !(GraphicsSettings::Get()->EnableGlobalSDF && EnumHasAnyFlags(context.View.Flags, ViewFlags::GlobalSDF)) &&
        !(EnumHasAnyFlags(context.View.Flags, ViewFlags::GI) &&
          context.List->Settings.GlobalIllumination.Mode == GlobalIlluminationMode::DDGI))
    {
        frame->Valid = true;
        return StageResult::Completed;
    }
    if (!KernelInitialized)
    {
        Kernel.Init();
        KernelInitialized = true;
    }
    if (!Kernel.IsSupported())
    {
        if (showDebug) PublishUnavailableDebug(*frame, context, TEXT("the GPU lacks the required compute or texture-format support for Global SDF"));
        frame->Valid = true;
        return StageResult::Completed;
    }
    if (!Kernel.IsReady())
        return StageResult::Skipped;
    Kernel.Invalidate(context.Buffers, ToSpan(frame->Scene.DirtyBounds));
    frame->Scene.Resources.HasSDF = !Kernel.Render(context, GPUDevice::Instance->GetMainContext(), frame->Scene.Resources.SDF);
    Statistics = GlobalSDFRenderer::GetUpdateStatistics(context.Buffers);
#if GPU_ENABLE_DEVELOPMENT
    if (showDebug && frame->Scene.Resources.HasSDF)
    {
        frame->Debug = PrepareColor(*frame, context.Buffers->GBuffer0);
        if (frame->Debug) Kernel.RenderDebug(context, GPUDevice::Instance->GetMainContext(), frame->Debug);
        GPUDevice::Instance->GetMainContext()->ResetRenderTarget();
        GPUDevice::Instance->GetMainContext()->ResetSR();
    }
#endif
    frame->Valid = frame->Scene.Resources.HasSDF;
    return frame->Valid ? StageResult::Completed : StageResult::Skipped;
}
GPUResource* GlobalSDFStage::GetOutputGPUResource(const String& name, int view) const
{
    if (name == TEXT("Debug")) return view >= 0 && view < Frames.Count() && Frames[view] && Frames[view]->Valid ? Frames[view]->Debug : nullptr;
    const auto* data = GetOutputWorldResources(TEXT("SDF"), view);
    return data ? (name == TEXT("Volume") ? data->SDF.Texture : name == TEXT("Mip Volume") ? data->SDF.TextureMip : nullptr) : nullptr;
}
