// Copyright (c) Wojciech Figat. All rights reserved.
#include "../SkyStage.h"
#include "../../RenderPipeline.h"
#include "../../Proxys/IRenderPipelineSkyDataProxy.h"
#include "../../RendererTypes/RenderPipelineWorldScene.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "Engine/Content/Content.h"
#include "Engine/Engine/Engine.h"
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUPass.h"
#include "Engine/Graphics/RenderTargetPool.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
namespace
{
    struct SkyCapture : RenderBuffers::CustomBuffer
    {
        GPUTexture* Cube = nullptr;
        Guid Source;
        uint64 LastCapture = 0;
        ~SkyCapture() override { if (Cube) RenderTargetPool::Release(Cube); }
    };
    void DrawSky(ISkyRenderer* sky, bool frustumBounds, Model* sphere, GPUContext* gpu, RenderContext& context)
    {
        float size = context.View.Far;
        Float3 center = context.View.Position;
        if (frustumBounds || context.View.IsOrthographicProjection())
        {
            BoundingSphere bounds; context.View.CullingFrustum.GetSphere(bounds);
            center = bounds.Center; size = (float)bounds.Radius;
        }
        Matrix scale, rotation;
        Matrix::Scaling(size / ((float)sphere->GetBox().GetSize().Y * .5f) * .95f, scale);
        Matrix::CreateWorld(center, Float3::Up, Float3::Backward, rotation);
        sky->ApplySky(gpu, context, scale * rotation);
        sphere->Render(gpu);
    }
}
SkyStage::SkyStage(const SpawnParams& params) : GeometryGBufferStage(params) {}
void SkyStage::Init()
{
    GeometryGBufferStage::Init();
    AddInput(TEXT("Skies"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
    AddOutput(TEXT("Sky Cubemap"), RenderGraphResourceType::CubeTexture, TEXT("Sky.Cubemap"));
}
void SkyStage::OnBeginFrame(RenderPipeline* pipeline)
{
    GeometryGBufferStage::OnBeginFrame(pipeline); Cubes.Clear(); Drawn = false;
}
StageResult SkyStage::Render(RenderPipeline* pipeline)
{
    Drawn = false;
    if (Publish(pipeline) != StageResult::Completed) return StageResult::Failed;
    const int32 index = pipeline->ActiveViewpointIndex;
    if (index >= Cubes.Count()) Cubes.Resize(index + 1);
    Cubes[index] = nullptr;
    RenderContext context;
    auto* buffers = GetInputRenderBuffers(pipeline, TEXT("GBuffer"));
    const auto* view = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    if (!PrepareWorldView(pipeline, view, buffers, GetInputViewSettings(pipeline, TEXT("Settings")), context)) return StageResult::Failed;
    struct Scope { RenderList* List; ~Scope() { RenderList::ReturnToPool(List); } } scope{context.List};
    if (EnumHasNoneFlags(context.View.Flags, ViewFlags::Sky)) return StageResult::Completed;
    IRenderPipelineSkyDataProxy* source = nullptr;
    ISkyRenderer* sky = nullptr;
    for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Skies")))
        if (auto* candidate = proxy ? dynamic_cast<IRenderPipelineSkyDataProxy*>(proxy->GetSourceProxy()) : nullptr)
            if ((sky = candidate->PrepareSky(context))) { source = candidate; break; }
    if (!sky) return StageResult::Completed;
    if (!Sphere) Sphere = Content::LoadAsyncInternal<Model>(TEXT("Engine/Models/Sphere"));
    if (!Sphere || !Sphere->CanBeRendered()) return StageResult::Completed;
    auto* gpu = GPUDevice::Instance->GetMainContext();
    auto* cache = buffers->GetCustomBuffer<SkyCapture>(TEXT("V2.SkyCapture"), false);
    cache->LastFrameUsed = Engine::FrameCount;
    if (!cache->Cube) cache->Cube = RenderTargetPool::Get(GPUTextureDescription::NewCube(16, PixelFormat::R11G11B10_Float));
    if (!cache->Cube) return StageResult::Failed;
    const uint64 interval = sky->IsDynamicSky() ? 4 : 240;
    if (cache->Source != source->GetSkyID() || Engine::FrameCount - cache->LastCapture >= interval)
    {
        const RenderView original = context.View;
        context.View.SetUpCube(10, 10000, original.Position);
        for (int32 face = 0; face < 6; face++)
        {
            context.View.SetFace(face);
            gpu->ResetRenderTarget(); gpu->ResetSR(); gpu->SetRenderTarget(cache->Cube->View(face));
            gpu->SetViewportAndScissors(16, 16);
            DrawSky(sky, source->UseFrustumBounds(), Sphere, gpu, context);
        }
        context.View = original; cache->Source = source->GetSkyID(); cache->LastCapture = Engine::FrameCount;
    }
    Cubes[index] = cache->Cube;
    auto* color = dynamic_cast<GPUTexture*>(GetInputResource(pipeline, TEXT("Color")));
    gpu->ResetRenderTarget(); gpu->ResetSR(); gpu->SetViewportAndScissors(view->Viewport);
    GPUTextureView* targets[] = { color->View(), buffers->GBuffer0->View(), buffers->GBuffer1->View(), buffers->GBuffer2->View(), buffers->GBuffer3->View() };
    {
        GPUDrawPass pass(gpu, buffers->DepthBuffer->View(), ToSpan(targets, ARRAY_COUNT(targets)));
        DrawSky(sky, source->UseFrustumBounds(), Sphere, gpu, context);
    }
    gpu->ResetRenderTarget(); gpu->ResetSR(); Drawn = true;
    return StageResult::Completed;
}
GPUResource* SkyStage::GetOutputGPUResource(const String& name, int32 view) const
{
    return name == TEXT("Sky Cubemap") ? (view >= 0 && view < Cubes.Count() ? Cubes[view] : nullptr)
        : GeometryGBufferStage::GetOutputGPUResource(name, view);
}
