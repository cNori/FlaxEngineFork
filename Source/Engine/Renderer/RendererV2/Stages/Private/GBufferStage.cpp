// Copyright (c) Wojciech Figat. All rights reserved.
#include "../GBufferStage.h"
#include "../../RendererTypes/LightEmissionRenderer.h"
#include "../../Proxys/IRenderPipelineLightDataProxy.h"
#include "../../Proxys/IRenderPipelineReflectionProbeDataProxy.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/GeometryDrawFrame.h"
#include "../../RendererTypes/RenderPipelineDrawCommands.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "../../RendererTypes/RenderPipelineWorldScene.h"
#include "Engine/Content/Assets/MaterialBase.h"
#include "Engine/Engine/Engine.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPUPass.h"
#include "Engine/Graphics/RenderTargetPool.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
namespace
{
struct MaterialAOVBuffers : RenderBuffers::CustomBuffer
{
    GPUTexture *Textures[3] = {};
    bool Active = false;
    ~MaterialAOVBuffers()
    {
        for (auto *texture : Textures)
            RenderTargetPool::Release(texture);
    }
};
} // namespace
GPUResource *GBufferStage::GetOutputGPUResource(const String &name, int32 view) const
{
    if (name.StartsWith(TEXT("AOV")))
    {
        auto *buffers = GetOutputRenderBuffers(TEXT("GBuffer"), view);
        const auto *aov =
            buffers ? buffers->FindCustomBuffer<MaterialAOVBuffers>(TEXT("V2.MaterialAOV"), false) : nullptr;
        if (aov && aov->Active)
            for (int i = 0; i < 3; i++)
                if (name == String::Format(TEXT("AOV{0}"), i))
                    return aov->Textures[i];
        return nullptr;
    }
    return GeometryGBufferStage::GetOutputGPUResource(name, view);
}
GBufferStage::GBufferStage(const SpawnParams &params) : GeometryGBufferStage(params)
{
}
void GBufferStage::Init()
{
    GeometryGBufferStage::Init();
    for (int i = 0; i < 3; i++)
        AddOutput(String::Format(TEXT("AOV{0}"), i), RenderGraphResourceType::RenderTarget,
                  String::Format(TEXT("Geometry.AOV{0}"), i));

    AddInput(TEXT("Batches"), RenderGraphResourceType::DrawBatches, TEXT("Geometry.Batches"));
}
MaterialShadingStage::MaterialShadingStage(const SpawnParams &params) : GBufferStage(params)
{
    ShadeOnly = true;
}
void MaterialShadingStage::Init()
{
    GBufferStage::Init();
    AddInput(TEXT("Lights"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
    AddInput(TEXT("Shadows"), RenderGraphResourceType::Shadows, TEXT("Shadows.Data"));
    AddInput(TEXT("Sky"), RenderGraphResourceType::CubeTexture, TEXT("Sky.Cubemap"));
    AddInput(TEXT("Probes"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
    AddInput(TEXT("Visibility"), RenderGraphResourceType::LightVisibility, TEXT("Lights.Visibility"));
}
StageResult GBufferStage::Render(RenderPipeline *pipeline)
{
    DrawnMeshes = SkippedObjects = 0;
    auto *batches = GetInputDrawCommands(pipeline, TEXT("Batches"));
    auto *buffers = GetInputRenderBuffers(pipeline, TEXT("GBuffer"));
    auto *color = dynamic_cast<GPUTexture *>(GetInputResource(pipeline, TEXT("Color")));
    const auto *view = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    if (!batches || !batches->Batched || batches->Forward || !buffers || !color || !view ||
        batches->Context.Buffers != buffers || batches->Context.View.ViewProjection() != view->View * view->Projection)
        return StageResult::Failed;
    auto context = batches->Context;
    context.View.Pass = DrawPass::GBuffer;
    RenderPipelineWorldScene shadingWorld;
    if (ShadeOnly)
    {
        bool closures = false;
        for (const auto &draw : context.List->DrawCalls)
            closures |= draw.Material->GetInfo().ShadingModel == MaterialShadingModel::CustomLit;
        for (const auto &draw : context.List->BatchedDrawCalls)
            closures |= draw.DrawCall.Material->GetInfo().ShadingModel == MaterialShadingModel::CustomLit;
        if (!closures)
            return Publish(pipeline);
        context.IsMaterialShadingPass = true;
        context.ForwardShadows = GetInputShadows(pipeline, TEXT("Shadows"));
        context.LightVisibility = GetInputLightVisibility(pipeline, TEXT("Visibility"));
        shadingWorld.Buffers = buffers;
        shadingWorld.Shadows = context.ForwardShadows;
        if (auto *sky = dynamic_cast<GPUTexture *>(GetInputResource(pipeline, TEXT("Sky"))))
            shadingWorld.Sky = sky->ViewArray();
        context.WorldScene = &shadingWorld;
        context.List->DirectionalLights.Clear();
        context.List->PointLights.Clear();
        context.List->SpotLights.Clear();
        context.List->SkyLights.Clear();
        context.List->EnvironmentProbes.Clear();
        for (auto *proxy : GetInputDataProxies(pipeline, TEXT("Lights")))
            if (auto *light = proxy ? dynamic_cast<IRenderPipelineLightDataProxy *>(proxy->GetSourceProxy()) : nullptr)
                light->AppendLightData(context);
        for (auto *proxy : GetInputDataProxies(pipeline, TEXT("Probes")))
            if (auto *probe =
                    proxy ? dynamic_cast<IRenderPipelineReflectionProbeDataProxy *>(proxy->GetSourceProxy()) : nullptr)
            {
                RenderEnvironmentProbeData data;
                if (probe->GetProbeData(context, data))
                    context.List->EnvironmentProbes.Add(data);
            }
    }
    if(ShadeOnly)LightEmissionRenderer::Prepare(*context.List);
    auto *gpu = GPUDevice::Instance->GetMainContext();
    gpu->ResetRenderTarget();
    gpu->ResetSR();
    gpu->SetViewportAndScissors(view->Viewport);
    if (!ShadeOnly)
    {
        gpu->ClearDepth(buffers->DepthBuffer->View());
        gpu->Clear(color->View(), Color::Transparent);
        gpu->Clear(buffers->GBuffer0->View(), Color::Transparent);
        gpu->Clear(buffers->GBuffer1->View(), Color::Transparent);
        gpu->Clear(buffers->GBuffer2->View(), Color(1, 0, 0, 0));
        gpu->Clear(buffers->GBuffer3->View(), Color::Transparent);
    }
    bool usesAOV = false;
    for (const auto &draw : context.List->DrawCalls)
        usesAOV |= EnumHasAnyFlags(draw.Material->GetInfo().FeaturesFlags, MaterialFeaturesFlags::MaterialAOV);
    for (const auto &draw : context.List->BatchedDrawCalls)
        usesAOV |= EnumHasAnyFlags(draw.DrawCall.Material->GetInfo().FeaturesFlags, MaterialFeaturesFlags::MaterialAOV);
    auto *aov = buffers->GetCustomBuffer<MaterialAOVBuffers>(TEXT("V2.MaterialAOV"), false);
    aov->Active = usesAOV;
    aov->LastFrameUsed = Engine::FrameCount;
    if (!usesAOV)
        for (auto *&texture : aov->Textures)
        {
            RenderTargetPool::Release(texture);
            texture = nullptr;
        }
    if (usesAOV)
        for (auto *&texture : aov->Textures)
        {
            if (!texture || texture->Size() != color->Size())
            {
                RenderTargetPool::Release(texture);
                texture = RenderTargetPool::Get(
                    GPUTextureDescription::New2D(color->Width(), color->Height(), PixelFormat::R16G16B16A16_Float));
            }
            if (!ShadeOnly)
                gpu->Clear(texture->View(), Color::Transparent);
        }
    GPUTextureView *targets[] = {color->View(),
                                 buffers->GBuffer0->View(),
                                 buffers->GBuffer1->View(),
                                 buffers->GBuffer2->View(),
                                 buffers->GBuffer3->View(),
                                 usesAOV ? aov->Textures[0]->View() : nullptr,
                                 usesAOV ? aov->Textures[1]->View() : nullptr,
                                 usesAOV ? aov->Textures[2]->View() : nullptr};
    if (ShadeOnly)
        for (int i = 1; i <= 4; i++)
            targets[i] = nullptr; // Preserve decals and the existing GBuffer.
    auto &draws = context.List->DrawCallsLists[(int32)DrawCallsListType::GBuffer];
    decltype(draws.Batches) originalBatches;
    decltype(draws.PreBatchedDrawCalls) prebatched;
    if (ShadeOnly)
    {
        originalBatches = MoveTemp(draws.Batches);
        prebatched = MoveTemp(draws.PreBatchedDrawCalls);
        for (const auto &batch : originalBatches)
            if (context.List->DrawCalls[draws.Indices[batch.StartIndex]].Material->GetInfo().ShadingModel ==
                MaterialShadingModel::CustomLit)
                draws.Batches.Add(batch);
        for (auto index : prebatched)
            if (context.List->BatchedDrawCalls[index].DrawCall.Material->GetInfo().ShadingModel ==
                MaterialShadingModel::CustomLit)
                draws.PreBatchedDrawCalls.Add(index);
    }
    {
        GPUDrawPass pass(gpu, buffers->DepthBuffer->View(), ToSpan(targets, usesAOV ? 8 : 5));
        context.List->ExecuteDrawCalls(context, DrawCallsListType::GBuffer);
    }
    gpu->ResetRenderTarget();
    if (ShadeOnly)
    {
        draws.Batches = MoveTemp(originalBatches);
        draws.PreBatchedDrawCalls = MoveTemp(prebatched);
        return Publish(pipeline);
    }
    gpu->ResetRenderTarget();
    auto *frame = buffers->GetCustomBuffer<GeometryDrawFrame>(TEXT("V2.OpaqueDraws"), false);
    frame->Reset();
    frame->LastFrameUsed = Engine::FrameCount;
    frame->Borrowed = true;
    frame->Lists.Add(context.List);
    DrawnMeshes = batches->Submitted;
    SkippedObjects = batches->Skipped;
    return Publish(pipeline);
}
