// Copyright (c) Wojciech Figat. All rights reserved.
#include "../GeometryDebugStage.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/RenderPipelineGeometrySubmission.h"
#include "../../RendererTypes/RenderPipelineWorldScene.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "../../Proxys/IRenderPipelineLightDataProxy.h"
#include "../../Proxys/IRenderPipelineDecalDataProxy.h"
#include "../../Proxys/IRenderPipelineSkyDataProxy.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/Models/Mesh.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPUPass.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Graphics/RenderTargetPool.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include "Engine/Graphics/Shaders/GPUShader.h"
#include "Engine/Graphics/Shaders/GPUConstantBuffer.h"
#include "Engine/Content/Content.h"
#include "Engine/Level/Level.h"
#include "Engine/Level/Scene/Scene.h"
#include "Engine/Debug/DebugDraw.h"
#include "Engine/Renderer/GBufferPass.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/Lighting/LightPass.h"
#include "Engine/Renderer/Editor/QuadOverdrawPass.h"
#include "Engine/Serialization/JsonTools.h"

GeometryDebugStage::GeometryDebugStage(const SpawnParams& params) : RenderPipelineStage(params) {}
GeometryDebugStage::~GeometryDebugStage()
{
    for (auto& frame : Views)
    {
        if (frame.Buffers) frame.Buffers->DeleteObjectNow();
        if (frame.Color) RenderTargetPool::Release(frame.Color);
#if USE_EDITOR && COMPILE_WITH_DEBUG_DRAW
        if (frame.DebugContext) DebugDraw::FreeContext(frame.DebugContext);
#endif
    }
}
void GeometryDebugStage::Configure(const String& settings)
{
    if (settings.IsEmpty()) return;
    JsonTools::Document json; json.Parse(StringAnsi(settings).Get());
    if (!json.HasParseError() && json.IsObject()) Mode = (GeometryDebugMode)JsonTools::GetInt(json, "Mode", (int)Mode);
}
void GeometryDebugStage::Init()
{
    AddInput(TEXT("Mode"), RenderGraphResourceType::Integer, TEXT("Debug.GeometryMode"));
    AddInput(TEXT("Objects"), RenderGraphResourceType::DataProxies, TEXT("View.VisibleObjects"));
    AddInput(TEXT("Lights"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
    AddInput(TEXT("Scene Objects"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("View.Viewpoint"));
    AddInput(TEXT("GBuffer"), RenderGraphResourceType::GBuffer, TEXT("GBuffer.Buffers"));
    AddInput(TEXT("Settings"), RenderGraphResourceType::ViewSettings, TEXT("View.Settings"));
    AddInput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("Scene.Color"));
    AddOutput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("Debug.GeometryColor"));
}
void GeometryDebugStage::OnBeginFrame(RenderPipeline*) { for (auto& frame : Views) frame.Output = nullptr; }
StageResult GeometryDebugStage::Render(RenderPipeline* pipeline)
{
#if GPU_ENABLE_DEVELOPMENT
    if (!pipeline || !pipeline->IsEditorWorld()) return StageResult::Skipped;
    const int index = pipeline->ActiveViewpointIndex;
    const int mode = (int)GetInputValue(pipeline, TEXT("Mode"), Variant((int)Mode));
    auto* input = dynamic_cast<GPUTexture*>(GetInputResource(pipeline, TEXT("Color")));
    auto* original = GetInputRenderBuffers(pipeline, TEXT("GBuffer"));
    const auto* viewpoint = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    if (index < 0 || !original || !viewpoint) return StageResult::Failed;
    if (!input) input = original->GBuffer0;
    if (!input || !input->IsAllocated()) return StageResult::Failed;
    if (mode < 18 || mode > 25) return StageResult::Skipped;
    if (index >= Views.Count()) Views.Resize(index + 1);
    auto& frame = Views[index]; frame.Output = nullptr;
    if (!frame.Buffers) frame.Buffers = ScriptingObject::NewObject<RenderBuffers>();
    if (frame.Buffers->Init(original->GetWidth(), original->GetHeight())) return StageResult::Failed;
    if (!frame.Color || frame.Color->Width() != input->Width() || frame.Color->Height() != input->Height())
    {
        if (frame.Color) RenderTargetPool::Release(frame.Color);
        frame.Color = RenderTargetPool::Get(GPUTextureDescription::New2D(input->Width(), input->Height(), PixelFormat::R16G16B16A16_Float));
    }
    if (!frame.Color) return StageResult::Failed;
    RenderContext context;
    if (!PrepareWorldView(pipeline, viewpoint, frame.Buffers, GetInputViewSettings(pipeline, TEXT("Settings")), context)) return StageResult::Failed;
    struct ListScope { RenderList* List; ~ListScope() { RenderList::ReturnToPool(List); } } scope{context.List};
    const ViewMode modes[] = { ViewMode::Wireframe, ViewMode::LODPreview, ViewMode::VertexColors, ViewMode::LightmapUVsDensity,
        ViewMode::MaterialComplexity, ViewMode::QuadOverdraw, ViewMode::LightOverlap, ViewMode::PhysicsColliders };
    context.View.Mode = modes[mode - 18];
    context.View.Pass = DrawPass::GBuffer | DrawPass::Forward | DrawPass::Distortion;
    auto* gpu = GPUDevice::Instance->GetMainContext();
    gpu->ResetRenderTarget(); gpu->ResetSR(); gpu->ResetUA();
    gpu->SetViewportAndScissors(viewpoint->Viewport);
    gpu->ClearDepth(frame.Buffers->DepthBuffer->View());
    gpu->Clear(frame.Color->View(), Color(0, 0, 0, 1));

#if USE_EDITOR && COMPILE_WITH_DEBUG_DRAW
    if (context.View.Mode == ViewMode::PhysicsColliders)
    {
        if (!frame.DebugContext) frame.DebugContext = DebugDraw::AllocateContext();
        auto* previous = DebugDraw::GetContext();
        DebugDraw::UpdateContext(frame.DebugContext, MAX_float);
        DebugDraw::SetContextOrigin(frame.DebugContext, context.View.Origin);
        DebugDraw::SetContext(frame.DebugContext); DebugDraw::SetView(context.View);
        Array<Actor*> roots;
        if (context.Task)
        {
            if (EnumHasAnyFlags(context.Task->ActorsSource, ActorsSources::Scenes)) Level::GetScenes(roots);
            else if (EnumHasAnyFlags(context.Task->ActorsSource, ActorsSources::CustomScenes))
                for (auto* scene : context.Task->CustomScenes) roots.Add(scene);
            if (EnumHasAnyFlags(context.Task->ActorsSource, ActorsSources::CustomActors))
                for (auto* actor : context.Task->CustomActors) roots.Add(actor);
        }
        Function<bool(Actor*)> collect = [&](Actor* actor)
        {
            if (!actor->IsActiveInHierarchy()) return false;
            if ((context.View.RenderLayersMask.Mask & actor->GetLayerMask()) != 0) DebugDraw::DrawDebugPhysics(actor, context.View);
            return true;
        };
        for (auto* actor : roots) if (actor) actor->TreeExecute(collect);
        DebugDraw::Draw(context, frame.Color->View(), nullptr, false);
        DebugDraw::SetContext(previous);
        gpu->ResetRenderTarget(); gpu->ResetSR(); frame.Output = frame.Color;
        return StageResult::Completed;
    }
#endif
    if (!Renderer::PrepareDebugPasses()) return StageResult::Failed;
    GBufferPass::Instance()->PreOverrideDrawCalls(context);
    for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Objects")))
    {
        if (proxy) RenderPipelineGeometrySubmission::Submit(*pipeline, *proxy, context);
    }
    for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Lights")))
        if (auto* light = proxy ? dynamic_cast<IRenderPipelineLightDataProxy*>(proxy->GetSourceProxy()) : nullptr) light->AppendLightData(context);
    if (context.View.Mode == ViewMode::QuadOverdraw)
    {
        // Decals and sky have separate submission paths from mesh/particle geometry.
        for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Scene Objects")))
        {
            auto* source = proxy ? proxy->GetSourceProxy() : nullptr;
            if (auto* decal = dynamic_cast<IRenderPipelineDecalDataProxy*>(source)) decal->SubmitDecal(context);
            else if (!context.List->Sky)
                if (auto* sky = dynamic_cast<IRenderPipelineSkyDataProxy*>(source)) sky->PrepareSky(context);
        }
        // Filter before batching, including externally instanced geometry. Unsupported
        // material domains must not bind a regular shader against the overdraw UAVs.
        for (auto type : { DrawCallsListType::GBuffer, DrawCallsListType::GBufferNoDecals, DrawCallsListType::Forward, DrawCallsListType::Distortion })
        {
            auto& list = context.List->DrawCallsLists[(int32)type];
            Array<int32> supported;
            for (int i = 0; i < list.Indices.Count(); i++)
            {
                const int index = list.Indices[i];
                if (EnumHasAnyFlags(context.List->DrawCalls[index].Material->GetDrawModes(), DrawPass::QuadOverdraw))
                    supported.Add(index);
            }
            list.Indices.Clear();
            for (int index : supported) list.Indices.Add(index);
            supported.Clear();
            for (int i = 0; i < list.PreBatchedDrawCalls.Count(); i++)
            {
                const int index = list.PreBatchedDrawCalls[i];
                if (EnumHasAnyFlags(context.List->BatchedDrawCalls[index].DrawCall.Material->GetDrawModes(), DrawPass::QuadOverdraw))
                    supported.Add(index);
            }
            list.PreBatchedDrawCalls.Clear();
            for (int index : supported) list.PreBatchedDrawCalls.Add(index);
        }
    }
    context.List->SortDrawCalls(context, false, DrawCallsListType::GBuffer);
    context.List->SortDrawCalls(context, false, DrawCallsListType::GBufferNoDecals);
    context.List->SortDrawCalls(context, true, DrawCallsListType::Forward);
    context.List->SortDrawCalls(context, true, DrawCallsListType::Distortion);
    if (context.View.Mode == ViewMode::QuadOverdraw)
    {
        if (!QuadOverdrawPass::Instance()->IsReady()) return StageResult::Skipped;
        QuadOverdrawPass::Instance()->Render(context, gpu, frame.Color->View());
    }
    else if (context.View.Mode == ViewMode::LightOverlap)
    {
        if (!LightPass::Instance()->IsReady()) return StageResult::Skipped;
        gpu->CopyResource(frame.Buffers->DepthBuffer, original->DepthBuffer);
        LightPass::Instance()->RenderDebug(context, gpu, frame.Color);
    }
    else if (context.View.Mode == ViewMode::Wireframe)
    {
        gpu->Draw(frame.Color, input);
        context.View.Pass = DrawPass::Wireframe;
        auto* cb = GPUDevice::Instance->QuadShader->GetCB(3);
        if (!cb || cb->GetSize() != sizeof(Float4) * 2) return StageResult::Failed;
        Float4 colors[2] = { Float4(.07f, .15f, .07f, .2f), Float4(.06f, .06f, .1f, .05f) };
        const auto draw = [&]()
        {
            context.List->ExecuteDrawCalls(context, DrawCallsListType::GBuffer);
            context.List->ExecuteDrawCalls(context, DrawCallsListType::GBufferNoDecals);
            context.List->ExecuteDrawCalls(context, DrawCallsListType::Forward);
        };
        gpu->SetRenderTarget(nullptr, frame.Color->View()); gpu->UpdateCB(cb, colors); gpu->BindCB(3, cb); draw();
        colors[0] = Float4(.2f, .1f, .15f, 1); colors[1] = Float4(.1f, .15f, .4f, .7f);
        gpu->UpdateCB(cb, colors); gpu->SetRenderTarget(original->GetReadOnlyDepthBuffer().RTV, frame.Color->View()); draw();
    }
    else
    {
        GBufferPass::Instance()->OverrideDrawCalls(context);
        context.View.Pass = DrawPass::GBuffer;
        GPUTextureView* targets[] = { frame.Color->View(), frame.Buffers->GBuffer0->View(), frame.Buffers->GBuffer1->View(), frame.Buffers->GBuffer2->View(), frame.Buffers->GBuffer3->View() };
        {
            GPUDrawPass pass(gpu, frame.Buffers->DepthBuffer->View(), ToSpan(targets, ARRAY_COUNT(targets)));
            context.List->ExecuteDrawCalls(context, DrawCallsListType::GBuffer);
            context.List->ExecuteDrawCalls(context, DrawCallsListType::GBufferNoDecals);
        }
        if (context.View.Mode == ViewMode::MaterialComplexity)
            GBufferPass::Instance()->DrawMaterialComplexity(context, gpu, frame.Color->View(), frame.Color->View());
        else
        {
            context.View.Pass = DrawPass::Forward;
            gpu->SetRenderTarget(frame.Buffers->GetReadOnlyDepthBuffer().RTV, frame.Color->View());
            context.List->ExecuteDrawCalls(context, DrawCallsListType::Forward);
        }
    }
    gpu->ResetRenderTarget(); gpu->ResetSR(); gpu->ResetUA(); frame.Output = frame.Color;
    return StageResult::Completed;
#else
    return StageResult::Skipped;
#endif
}
GPUResource* GeometryDebugStage::GetOutputGPUResource(const String& name, int32 view) const
{
    return name == TEXT("Color") && view >= 0 && view < Views.Count() ? Views[view].Output : nullptr;
}
