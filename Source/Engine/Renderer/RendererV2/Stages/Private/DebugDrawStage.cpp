// Copyright (c) Wojciech Figat. All rights reserved.
#include "../DebugDrawStage.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/RenderPipelineDebugDrawData.h"
#include "../../RendererTypes/RenderPipelineWorldScene.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/RenderTargetPool.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include "Engine/Debug/DebugDraw.h"
#include "Engine/Serialization/JsonTools.h"

DebugDrawStage::DebugDrawStage(const SpawnParams& p) : RenderPipelineStage(p) {}
DebugDrawStage::~DebugDrawStage()
{
    for (auto& frame : Frames)
    {
        if (frame.Color) RenderTargetPool::Release(frame.Color);
#if USE_EDITOR && COMPILE_WITH_DEBUG_DRAW
        if (frame.Context) DebugDraw::FreeContext(frame.Context);
#endif
    }
}
void DebugDrawStage::Configure(const String& settings)
{
    if (settings.IsEmpty()) return;
    JsonTools::Document json; json.Parse(StringAnsi(settings).Get());
    if (json.HasParseError() || !json.IsObject()) return;
    Enabled=JsonTools::GetBool(json,"Enabled",Enabled);
    Categories=(RenderPipelineDebugDrawCategory)JsonTools::GetInt(json,"Categories",(int32)Categories);
}
void DebugDrawStage::Init()
{
    AddInput(TEXT("General"),RenderGraphResourceType::Boolean,TEXT("Debug.Category1"));
    AddInput(TEXT("Point Lights"),RenderGraphResourceType::Boolean,TEXT("Debug.Category2"));
    AddInput(TEXT("Spot Lights"),RenderGraphResourceType::Boolean,TEXT("Debug.Category4"));
    AddInput(TEXT("Directional Lights"),RenderGraphResourceType::Boolean,TEXT("Debug.Category8"));
    AddInput(TEXT("Other Lights"),RenderGraphResourceType::Boolean,TEXT("Debug.Category16"));
    AddInput(TEXT("Untrusted Bounds"),RenderGraphResourceType::Boolean,TEXT("Debug.Category32"));

    AddInput(TEXT("Draw"),RenderGraphResourceType::Boolean,TEXT("Debug.Enabled"));
    AddInput(TEXT("Primitives"),RenderGraphResourceType::DebugDraw,TEXT("Editor.VisiblePrimitives"));
    AddInput(TEXT("Color"),RenderGraphResourceType::RenderTarget,TEXT("Scene.Color"));
    AddInput(TEXT("GBuffer"),RenderGraphResourceType::GBuffer,TEXT("GBuffer.Buffers"));
    AddInput(TEXT("Viewpoint"),RenderGraphResourceType::Viewpoint,TEXT("View.Viewpoint"));
    AddOutput(TEXT("Color"),RenderGraphResourceType::RenderTarget,TEXT("Editor.DrawColor"));
}
void DebugDrawStage::OnBeginFrame(RenderPipeline*) { for (auto& frame : Frames) frame.Output=nullptr; }
StageResult DebugDrawStage::Render(RenderPipeline* pipeline)
{
    if (!pipeline || !pipeline->IsEditorWorld()) return StageResult::Skipped;
#if USE_EDITOR && COMPILE_WITH_DEBUG_DRAW
    const int32 index=pipeline->ActiveViewpointIndex;
    auto* input=dynamic_cast<GPUTexture*>(GetInputResource(pipeline,TEXT("Color")));
    const auto* data=GetInputDebugDrawData(pipeline,TEXT("Primitives"));
    const auto* viewpoint=GetInputViewpoint(pipeline,TEXT("Viewpoint"));
    if (index<0 || !input || !input->IsAllocated() || input->IsDepthStencil()) return StageResult::Failed;
    if (index>=Frames.Count()) Frames.Resize(index+1);
    auto& frame=Frames[index]; frame.Output=input;
    if (!(bool)GetInputValue(pipeline,TEXT("Draw"),Variant(Enabled)) || Categories==RenderPipelineDebugDrawCategory::None || !data || !data->Primitives) return StageResult::Completed;
    RenderContext view;
    if (!PrepareWorldView(pipeline,viewpoint,GetInputRenderBuffers(pipeline,TEXT("GBuffer")),nullptr,view)) return StageResult::Failed;
    struct Scope { RenderList* List; void* Context; ~Scope() { DebugDraw::SetContext(Context); RenderList::ReturnToPool(List); } } scope{view.List,DebugDraw::GetContext()};
    if (!frame.Context) frame.Context=DebugDraw::AllocateContext();
    DebugDraw::UpdateContext(frame.Context,MAX_float); DebugDraw::SetContextOrigin(frame.Context,view.View.Origin);
    auto categories=RenderPipelineDebugDrawCategory::None;
    if ((bool)GetInputValue(pipeline,TEXT("General"),Variant(EnumHasAnyFlags(Categories,(RenderPipelineDebugDrawCategory)1)))) categories|=(RenderPipelineDebugDrawCategory)1;
    if ((bool)GetInputValue(pipeline,TEXT("Point Lights"),Variant(EnumHasAnyFlags(Categories,(RenderPipelineDebugDrawCategory)2)))) categories|=(RenderPipelineDebugDrawCategory)2;
    if ((bool)GetInputValue(pipeline,TEXT("Spot Lights"),Variant(EnumHasAnyFlags(Categories,(RenderPipelineDebugDrawCategory)4)))) categories|=(RenderPipelineDebugDrawCategory)4;
    if ((bool)GetInputValue(pipeline,TEXT("Directional Lights"),Variant(EnumHasAnyFlags(Categories,(RenderPipelineDebugDrawCategory)8)))) categories|=(RenderPipelineDebugDrawCategory)8;
    if ((bool)GetInputValue(pipeline,TEXT("Other Lights"),Variant(EnumHasAnyFlags(Categories,(RenderPipelineDebugDrawCategory)16)))) categories|=(RenderPipelineDebugDrawCategory)16;
    if ((bool)GetInputValue(pipeline,TEXT("Untrusted Bounds"),Variant(EnumHasAnyFlags(Categories,(RenderPipelineDebugDrawCategory)32)))) categories|=(RenderPipelineDebugDrawCategory)32;
    for (const auto& batch : data->Batches)
        if (EnumHasAnyFlags(categories,batch.Category)) DebugDraw::AppendContext(frame.Context,batch.Context);
    if (!DebugDraw::GetPrimitiveCount(frame.Context)) return StageResult::Completed;
    if (frame.Color && (frame.Color->Width()!=input->Width() || frame.Color->Height()!=input->Height() || frame.Color->Format()!=input->Format()))
    { RenderTargetPool::Release(frame.Color); frame.Color=nullptr; }
    if (!frame.Color) frame.Color=RenderTargetPool::Get(input->GetDescription());
    if (!frame.Color) return StageResult::Failed;
    auto* gpu=GPUDevice::Instance->GetMainContext(); gpu->ResetRenderTarget(); gpu->ResetSR(); gpu->Draw(frame.Color,input);
    gpu->SetViewportAndScissors(viewpoint->Viewport); DebugDraw::SetContext(frame.Context);
    DebugDraw::Draw(view,frame.Color->View(),nullptr,true);
    gpu->ResetRenderTarget(); gpu->ResetSR(); frame.Output=frame.Color;
    return StageResult::Completed;
#else
    return StageResult::Skipped;
#endif
}
GPUResource* DebugDrawStage::GetOutputGPUResource(const String& name,int32 view) const
{ return name==TEXT("Color") && view>=0 && view<Frames.Count() ? Frames[view].Output : nullptr; }
