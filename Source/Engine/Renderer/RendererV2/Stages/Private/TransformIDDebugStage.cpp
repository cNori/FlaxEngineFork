// Copyright (c) Wojciech Figat. All rights reserved.
#include "../TransformIDDebugStage.h"
#include "../../RenderPipeline.h"
#include "../../Proxys/IRenderPipelineMeshDataProxy.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "Engine/Graphics/GPUBuffer.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPUPipelineState.h"
#include "Engine/Graphics/Models/Mesh.h"
#include "Engine/Graphics/RenderTargetPool.h"
#include "Engine/Graphics/Shaders/GPUShader.h"
#include "Engine/Graphics/Shaders/GPUConstantBuffer.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include <cmath>

TransformIDDebugStage::TransformIDDebugStage(const SpawnParams& params) : RenderPipelineStage(params) {}
TransformIDDebugStage::~TransformIDDebugStage()
{
    SAFE_DELETE_GPU_RESOURCE(State);
    for (auto& view : Views)
    {
        if (view.Color) RenderTargetPool::Release(view.Color);
        if (view.Depth) RenderTargetPool::Release(view.Depth);
    }
}
void TransformIDDebugStage::Init()
{
    AddInput(TEXT("Objects"), RenderGraphResourceType::DataProxies, TEXT("View.SortedObjects"), TEXT("WarpedDataProxy"));
    AddInput(TEXT("Viewpoint"), RenderGraphResourceType::Viewpoint, TEXT("View.Viewpoint"));
    AddInput(TEXT("Transforms"), RenderGraphResourceType::Buffer, TEXT("View.Transforms"));
    AddOutput(TEXT("Color"), RenderGraphResourceType::RenderTarget, TEXT("Debug.TransformIDs"));
}
void TransformIDDebugStage::OnBeginFrame(RenderPipeline* pipeline)
{
    for (auto& view : Views) view.Valid = false;
}
StageResult TransformIDDebugStage::Render(RenderPipeline* pipeline)
{
    if (!pipeline || !GPUDevice::Instance) return StageResult::Failed;
    const int32 index = pipeline->ActiveViewpointIndex;
    const auto* viewpoint = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    auto* buffer = dynamic_cast<GPUBuffer*>(GetInputResource(pipeline, TEXT("Transforms")));
    if (!viewpoint || index < 0 || !buffer || buffer != pipeline->GetTransformBuffer()) return StageResult::Failed;
    const auto& viewport = viewpoint->Viewport;
    const double right = static_cast<double>(viewport.X) + viewport.Width;
    const double bottom = static_cast<double>(viewport.Y) + viewport.Height;
    const auto limit = GPUDevice::Instance->Limits.MaximumTexture2DSize;
    if (!std::isfinite(viewport.X) || !std::isfinite(viewport.Y) || viewport.X < 0 || viewport.Y < 0
        || !std::isfinite(viewport.Width) || !std::isfinite(viewport.Height) || viewport.Width <= 0 || viewport.Height <= 0
        || !std::isfinite(right) || !std::isfinite(bottom) || right > limit || bottom > limit) return StageResult::Failed;
    auto* shader = GPUDevice::Instance->QuadShader;
    if (!shader || !shader->GetVS("VS_TransformID") || !shader->GetPS("PS_TransformID")) return StageResult::Failed;
    if (!State) State = GPUDevice::Instance->CreatePipelineState();
    if (!State->IsValid())
    {
        auto description = GPUPipelineState::Description::Default;
        description.VS = shader->GetVS("VS_TransformID");
        description.PS = shader->GetPS("PS_TransformID");
        description.CullMode = CullMode::TwoSided;
        if (State->Init(description)) return StageResult::Failed;
    }
    if (index >= Views.Count()) Views.Resize(index + 1);
    auto& view = Views[index];
    view.Valid = false;
    const int32 width = static_cast<int32>(std::ceil(right)), height = static_cast<int32>(std::ceil(bottom));
    if (!view.Color || view.Color->Width() != width || view.Color->Height() != height)
    {
        if (view.Color) RenderTargetPool::Release(view.Color);
        if (view.Depth) RenderTargetPool::Release(view.Depth);
        view.Color = RenderTargetPool::Get(GPUTextureDescription::New2D(width, height, PixelFormat::R8G8B8A8_UNorm));
        view.Depth = RenderTargetPool::Get(GPUTextureDescription::New2D(width, height, PixelFormat::D32_Float, GPUTextureFlags::DepthStencil));
    }
    if (!view.Color || !view.Depth || !view.Color->IsAllocated() || !view.Depth->IsAllocated()) return StageResult::Failed;
    struct ShaderData
    {
        Matrix ViewProjection;
        uint32 Base, Index, Generation, Padding = 0;
    };
    static_assert(sizeof(ShaderData) == 80, "Transform ID debug shader layout must match");
    auto* cb = shader->GetCB(1);
    if (!cb || cb->GetSize() != sizeof(ShaderData)) return StageResult::Failed;
    ShaderData data;
    data.ViewProjection = viewpoint->View * viewpoint->Projection;
    auto* context = GPUDevice::Instance->GetMainContext();
    context->ResetRenderTarget();
    context->ResetSR();
    context->SetViewportAndScissors(viewport);
    context->Clear(view.Color->View(), Color(0, 0, 0, 1));
    context->ClearDepth(view.Depth->View());
    context->SetRenderTarget(view.Depth->View(), view.Color->View());
    context->SetState(State);
    context->BindCB(1, cb);
    context->BindSR(0, buffer->View());
    for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Objects")))
    {
        auto* meshProxy = proxy ? dynamic_cast<IRenderPipelineMeshDataProxy*>(proxy->GetSourceProxy()) : nullptr;
        Matrix matrix;
        if (!meshProxy || !pipeline->Transforms.GetMatrix(proxy->GetRenderTransformID(), proxy->GetTransformTableBase(), matrix)) continue;
        const auto id = proxy->GetRenderTransformID();
        data.Base = proxy->GetTransformTableBase(); data.Index = id.Index; data.Generation = id.Generation;
        context->UpdateCB(cb, &data);
        for (int32 section = 0; section < meshProxy->GetMeshCount(); section++)
        {
            const auto* mesh = meshProxy->GetMesh(section);
            if (mesh && mesh->IsInitialized()) mesh->Render(context);
        }
    }
    context->ResetRenderTarget();
    context->ResetSR();
    view.Valid = true;
    return StageResult::Completed;
}
GPUResource* TransformIDDebugStage::GetOutputGPUResource(const String& name, int32 viewpointIndex) const
{
    return name == TEXT("Color") && viewpointIndex >= 0 && viewpointIndex < Views.Count() && Views[viewpointIndex].Valid ? Views[viewpointIndex].Color : nullptr;
}
