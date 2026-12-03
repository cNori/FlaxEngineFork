// Copyright (c) Wojciech Figat. All rights reserved.
#include "ScreenSpaceReflectionsPass.h"
#include "Engine/Renderer/Utils/GlobalSignDistanceFieldPass.h"
#include "Engine/Renderer/GI/GlobalSurfaceAtlasPass.h"
#include "Engine/Renderer/RenderList.h"
#include "Engine/Graphics/RenderContext.h"
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Graphics/GPUDevice.h"

GPUTexture* ScreenSpaceReflectionsPass::Render(RenderContext& context, GPUTextureView* reflections, GPUTextureView* color)
{
    GlobalSDFRenderer::BindingData sdf;
    SurfaceAtlasRenderer::BindingData atlas;
    const auto& settings = context.List->Settings;
    const bool traceWorld = settings.ScreenSpaceReflections.TraceMode == ReflectionsTraceMode::SoftwareTracing &&
        EnumHasAnyFlags(context.View.Flags, ViewFlags::GI) && settings.GlobalIllumination.Mode == GlobalIlluminationMode::DDGI &&
        !GlobalSignDistanceFieldPass::Instance()->Render(context, GPUDevice::Instance->GetMainContext(), sdf) &&
        !GlobalSurfaceAtlasPass::Instance()->Render(context, GPUDevice::Instance->GetMainContext(), atlas);
    return ScreenSpaceReflectionsRenderer::Render(context, reflections, color, context.Buffers->TemporalSSR,
        context.Buffers->LastFrameTemporalSSR, context.Task && context.Task->IsCameraCut,
        traceWorld ? &sdf : nullptr, traceWorld ? &atlas : nullptr);
}
