// Copyright (c) Wojciech Figat. All rights reserved.
#include "../MotionVectorsStage.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "../../RendererTypes/GeometryDrawFrame.h"
#include "../../RendererTypes/RenderPipelineWorldScene.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUPass.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
MotionVectorsStage::MotionVectorsStage(const SpawnParams& params) : GeometryGBufferStage(params) {}
MotionVectorsStage::~MotionVectorsStage() { if (Initialized) Kernel.Dispose(); }
StageResult MotionVectorsStage::Render(RenderPipeline* pipeline)
{
    auto* buffers = GetInputRenderBuffers(pipeline, TEXT("GBuffer"));
    const auto* view = GetInputViewpoint(pipeline, TEXT("Viewpoint"));
    if (!buffers || !view) return StageResult::Failed;
    auto* frame = buffers->GetCustomBuffer<GeometryDrawFrame>(TEXT("V2.OpaqueDraws"), false);
    if (!frame->NonReceiversDrawn)
    {
        RenderContext context;
        if (!PrepareWorldView(pipeline, view, buffers, GetInputViewSettings(pipeline, TEXT("Settings")), context)) return StageResult::Failed;
        auto* gpu = GPUDevice::Instance->GetMainContext();
        auto* color = dynamic_cast<GPUTexture*>(GetInputResource(pipeline, TEXT("Color")));
        if (!color) { RenderList::ReturnToPool(context.List); return StageResult::Failed; }
        GPUTextureView* targets[] = {color->View(), buffers->GBuffer0->View(), buffers->GBuffer1->View(), buffers->GBuffer2->View(), buffers->GBuffer3->View()};
        gpu->ResetRenderTarget(); gpu->ResetSR(); gpu->SetViewportAndScissors(view->Viewport);
        { GPUDrawPass pass(gpu, buffers->DepthBuffer->View(), ToSpan(targets, ARRAY_COUNT(targets))); frame->DrawNonReceivers(context); }
        gpu->ResetRenderTarget(); RenderList::ReturnToPool(context.List);
    }
    if (view->MotionVectors)
    {
        if (!Initialized) { if (Kernel.Init()) return StageResult::Failed; Initialized = true; }
        if (!Kernel.IsReady()) return StageResult::Skipped;
        RenderContext context;
        if (!PrepareWorldView(pipeline, view, buffers, GetInputViewSettings(pipeline, TEXT("Settings")), context)) return StageResult::Failed;
        RenderList::ReturnToPool(context.List);
        bool camera = true;
        for (auto* list : frame->Lists)
        {
            context.List = list;
            if (Kernel.Render(context, camera)) return StageResult::Failed;
            camera = false;
        }
    }
    frame->Reset();
    return Publish(pipeline);
}
