// Copyright (c) Wojciech Figat. All rights reserved.
#include "../SurfaceAtlasStage.h"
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

SurfaceAtlasStage::SurfaceAtlasStage(const SpawnParams& params) : WorldLightingStageBase(params) {}
SurfaceAtlasStage::~SurfaceAtlasStage()
{
    if (KernelInitialized)
        Kernel.Dispose();
}
void SurfaceAtlasStage::Init()
{
    AddWorldInputs(false, true);
    AddInput(TEXT("SDF"), RenderGraphResourceType::WorldLighting, TEXT("World.SDF"));
    AddOutput(TEXT("Debug"), RenderGraphResourceType::RenderTarget, TEXT("World.SurfaceAtlasDebug"));
    AddOutput(TEXT("Surface Atlas"), RenderGraphResourceType::WorldLighting, TEXT("World.SurfaceAtlas"));
    AddOutput(TEXT("Albedo"), RenderGraphResourceType::RenderTarget, TEXT("World.AtlasAlbedo"));
    AddOutput(TEXT("Lighting"), RenderGraphResourceType::RenderTarget, TEXT("World.AtlasLighting"));
    AddOutput(TEXT("Depth"), RenderGraphResourceType::RenderTarget, TEXT("World.AtlasDepth"));
}
StageResult SurfaceAtlasStage::Render(RenderPipeline* pipeline)
{
    const auto* input = GetInputWorldResources(pipeline, TEXT("SDF"));
    if (!input)
        return StageResult::Skipped;
    RenderContext context;
    auto* frame = PrepareFrame(pipeline, input, context, false, true);
    if (!frame)
        return StageResult::Failed;
    ListScope scope{context.List};
    const bool showDebug = context.View.Mode == ViewMode::GlobalSurfaceAtlas;
    if (!input->HasSDF || (!showDebug && (EnumHasNoneFlags(context.View.Flags, ViewFlags::GI) ||
        context.List->Settings.GlobalIllumination.Mode != GlobalIlluminationMode::DDGI)))
    {
        if (showDebug) PublishUnavailableDebug(*frame, context, TEXT("the scene has no supported Global SDF input"));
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
        if (showDebug) PublishUnavailableDebug(*frame, context, TEXT("the GPU does not support the surface atlas"));
        frame->Valid = true;
        return StageResult::Completed;
    }
    if (!Kernel.IsReady())
        return StageResult::Skipped;
    if (input->Geometry)
        for (void* key : input->Geometry->DirtyObjects)
            Kernel.InvalidateObject(context.Buffers, key);
    for (const auto& id : frame->Scene.DirtyLights)
        Kernel.InvalidateLight(context.Buffers, id);
    frame->Scene.Resources.HasSurfaceAtlas =
        !Kernel.Render(context, GPUDevice::Instance->GetMainContext(), frame->Scene.Resources.SurfaceAtlas);
#if GPU_ENABLE_DEVELOPMENT
    if (showDebug && frame->Scene.Resources.HasSurfaceAtlas)
    {
        frame->Debug = PrepareColor(*frame, context.Buffers->GBuffer0);
        if (frame->Debug) Kernel.RenderDebug(context, GPUDevice::Instance->GetMainContext(), frame->Debug);
        GPUDevice::Instance->GetMainContext()->ResetRenderTarget();
        GPUDevice::Instance->GetMainContext()->ResetSR();
    }
#endif
    frame->Valid = frame->Scene.Resources.HasSurfaceAtlas;
    return frame->Valid ? StageResult::Completed : StageResult::Skipped;
}
GPUResource* SurfaceAtlasStage::GetOutputGPUResource(const String& name, int view) const
{
    if (name == TEXT("Debug")) return view >= 0 && view < Frames.Count() && Frames[view] && Frames[view]->Valid ? Frames[view]->Debug : nullptr;
    const auto* data = GetOutputWorldResources(TEXT("Surface Atlas"), view);
    return data ? (name == TEXT("Albedo")     ? data->SurfaceAtlas.AtlasGBuffer0
                   : name == TEXT("Lighting") ? data->SurfaceAtlas.AtlasLighting
                   : name == TEXT("Depth")    ? data->SurfaceAtlas.AtlasDepth
                                              : nullptr)
                : nullptr;
}
