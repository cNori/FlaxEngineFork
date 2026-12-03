// Copyright (c) Wojciech Figat. All rights reserved.
#include "../DecalStage.h"
#include "../../RenderPipeline.h"
#include "../../Proxys/IRenderPipelineDecalDataProxy.h"
#include "../../RendererTypes/RenderPipelineWorldScene.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "../../RendererTypes/GeometryDrawFrame.h"
#include "Engine/Content/Content.h"
#include "Engine/Content/Assets/MaterialBase.h"
#include "Engine/Core/Collections/Sorting.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUPass.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
DecalStage::DecalStage(const SpawnParams& params) : GeometryGBufferStage(params) {}
void DecalStage::Init()
{
    GeometryGBufferStage::Init();
    AddInput(TEXT("Decals"), RenderGraphResourceType::DataProxies, TEXT("Scene.Objects"));
}
StageResult DecalStage::Render(RenderPipeline* pipeline)
{
    DrawnDecals = 0;
    if (Publish(pipeline) != StageResult::Completed) return StageResult::Failed;
    auto* buffers = GetInputRenderBuffers(pipeline, TEXT("GBuffer"));
    auto* color = dynamic_cast<GPUTexture*>(GetInputResource(pipeline, TEXT("Color")));
    const auto* view = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    RenderContext renderContext;
    if (!PrepareWorldView(pipeline, view, buffers, GetInputViewSettings(pipeline, TEXT("Settings")), renderContext)) return StageResult::Failed;
    struct Scope { RenderList* List; ~Scope() { RenderList::ReturnToPool(List); } } scope{renderContext.List};
    for (auto* proxy : GetInputDataProxies(pipeline, TEXT("Decals")))
        if (auto* decal = proxy ? dynamic_cast<IRenderPipelineDecalDataProxy*>(proxy->GetSourceProxy()) : nullptr) decal->SubmitDecal(renderContext);
    auto* context = GPUDevice::Instance->GetMainContext();
    context->ResetRenderTarget(); context->ResetSR(); context->SetViewportAndScissors(view->Viewport);
    auto& decals = renderContext.List->Decals;
    if (!decals.IsEmpty())
    {
        if (!Box) Box = Content::LoadAsyncInternal<Model>(TEXT("Engine/Models/Box"));
        if (!Box || !Box->CanBeRendered()) return StageResult::Completed;
        auto* boxModel = Box.Get();
        auto* lightBuffer = color->View();
        GPUTextureView* depthBuffer = EnumHasAnyFlags(buffers->DepthBuffer->Flags(), GPUTextureFlags::ReadOnlyDepthView) ? buffers->DepthBuffer->ViewReadOnlyDepth() : nullptr;
    // Sort decals from the lowest order to the highest order
    Sorting::QuickSort(decals.Get(), decals.Count(), +[](const RenderDecalData& a, const RenderDecalData& b) { return a.SortOrder == b.SortOrder ? (uintptr)a.Material < (uintptr)b.Material : a.SortOrder < b.SortOrder; });

    // Prepare
    DrawCall drawCall;
    MaterialBase::BindParameters bindParams(context, renderContext, drawCall);
    bindParams.BindViewData();
    MaterialDecalBlendingMode decalBlendingMode = (MaterialDecalBlendingMode)-1;
    MaterialUsageFlags usageFlags = (MaterialUsageFlags)-1;
    boxModel->LODs.Get()->Meshes.Get()->GetDrawCallGeometry(drawCall);
    context->BindVB(ToSpan(drawCall.Geometry.VertexBuffers, 3));
    context->BindIB(drawCall.Geometry.IndexBuffer);
    context->ResetRenderTarget();

    // Draw all decals
    for (int32 i = 0; i < decals.Count(); i++)
    {
        const RenderDecalData& decal = decals.Get()[i];

        // Bind output (skip if won't change in-between decals)
        const MaterialInfo& info = decal.Material->GetInfo();
        const MaterialUsageFlags infoUsageFlags = info.UsageFlags & (MaterialUsageFlags::UseEmissive | MaterialUsageFlags::UseNormal);
        if (decalBlendingMode != info.DecalBlendingMode || usageFlags != infoUsageFlags)
        {
            decalBlendingMode = info.DecalBlendingMode;
            usageFlags = infoUsageFlags;
            switch (decalBlendingMode)
            {
            case MaterialDecalBlendingMode::Translucent:
            {
                GPUTextureView* targetBuffers[4];
                int32 count = 2;
                targetBuffers[0] = buffers->GBuffer0->View();
                targetBuffers[1] = buffers->GBuffer2->View();
                if (EnumHasAnyFlags(usageFlags, MaterialUsageFlags::UseEmissive))
                {
                    count++;
                    targetBuffers[2] = lightBuffer;
                    if (EnumHasAnyFlags(usageFlags, MaterialUsageFlags::UseNormal))
                    {
                        count++;
                        targetBuffers[3] = buffers->GBuffer1->View();
                    }
                }
                else if (EnumHasAnyFlags(usageFlags, MaterialUsageFlags::UseNormal))
                {
                    count++;
                    targetBuffers[2] = buffers->GBuffer1->View();
                }
                context->SetRenderTarget(depthBuffer, ToSpan(targetBuffers, count));
                break;
            }
            case MaterialDecalBlendingMode::Stain:
            {
                context->SetRenderTarget(depthBuffer, buffers->GBuffer0->View());
                break;
            }
            case MaterialDecalBlendingMode::Normal:
            {
                context->SetRenderTarget(depthBuffer, buffers->GBuffer1->View());
                break;
            }
            case MaterialDecalBlendingMode::Emissive:
            {
                context->SetRenderTarget(depthBuffer, lightBuffer);
                break;
            }
            }
        }

        // Draw decal
        drawCall.World = decal.World;
        drawCall.SortKey = (uint64)decal.RenderLayersMask;
        decal.Material->Bind(bindParams);
        // TODO: use hardware instancing
        context->DrawIndexed(drawCall.Draw.IndicesCount);
    }

    context->ResetSR();
    DrawnDecals = decals.Count();
    }
    context->ResetRenderTarget(); context->ResetSR();
    GPUTextureView* targets[] = {color->View(), buffers->GBuffer0->View(), buffers->GBuffer1->View(), buffers->GBuffer2->View(), buffers->GBuffer3->View()};
    { GPUDrawPass pass(context, buffers->DepthBuffer->View(), ToSpan(targets, ARRAY_COUNT(targets))); buffers->GetCustomBuffer<GeometryDrawFrame>(TEXT("V2.OpaqueDraws"), false)->DrawNonReceivers(renderContext); }
    context->ResetRenderTarget(); context->ResetSR();
    return StageResult::Completed;
}
