// Copyright (c) Wojciech Figat. All rights reserved.
#include "../DebugDrawSubmitStage.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/RenderPipelineWorldScene.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "../../Proxys/IRenderPipelineLightDataProxy.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Debug/DebugDraw.h"
#include "Engine/Serialization/JsonTools.h"

DebugDrawSubmitStage::DebugDrawSubmitStage(const SpawnParams& p) : DebugDrawDataStage(p) {}
void DebugDrawSubmitStage::Configure(const String& settings)
{
    if (settings.IsEmpty()) return;
    JsonTools::Document json; json.Parse(StringAnsi(settings).Get());
    if (!json.HasParseError() && json.IsObject()) Categories = (RenderPipelineDebugDrawCategory)JsonTools::GetInt(json,"Categories",(int32)Categories);
}
void DebugDrawSubmitStage::Init()
{
    AddInput(TEXT("General"),RenderGraphResourceType::Boolean,TEXT("Debug.Category1"));
    AddInput(TEXT("Point Lights"),RenderGraphResourceType::Boolean,TEXT("Debug.Category2"));
    AddInput(TEXT("Spot Lights"),RenderGraphResourceType::Boolean,TEXT("Debug.Category4"));
    AddInput(TEXT("Directional Lights"),RenderGraphResourceType::Boolean,TEXT("Debug.Category8"));
    AddInput(TEXT("Other Lights"),RenderGraphResourceType::Boolean,TEXT("Debug.Category16"));
    AddInput(TEXT("Untrusted Bounds"),RenderGraphResourceType::Boolean,TEXT("Debug.Category32"));

    AddInput(TEXT("Objects"),RenderGraphResourceType::DataProxies,TEXT("EditorScene.Objects"));
    AddInput(TEXT("Viewpoint"),RenderGraphResourceType::Viewpoint,TEXT("View.Viewpoint"));
    AddInput(TEXT("GBuffer"),RenderGraphResourceType::GBuffer,TEXT("GBuffer.Buffers"));
    AddOutput(TEXT("Primitives"),RenderGraphResourceType::DebugDraw,TEXT("Editor.Primitives"));
}
StageResult DebugDrawSubmitStage::Render(RenderPipeline* pipeline)
{
    if (!pipeline || !pipeline->IsEditorWorld()) return StageResult::Skipped;
#if USE_EDITOR && COMPILE_WITH_DEBUG_DRAW
    const auto* viewpoint = GetInputViewpoint(pipeline,TEXT("Viewpoint"));
    RenderContext view;
    if (!PrepareWorldView(pipeline,viewpoint,GetInputRenderBuffers(pipeline,TEXT("GBuffer")),nullptr,view)) return StageResult::Failed;
    struct Scope { RenderList* List; void* Context; ~Scope() { DebugDraw::SetContext(Context); RenderList::ReturnToPool(List); } } scope{view.List,DebugDraw::GetContext()};
    auto& data = ResetView(pipeline->ActiveViewpointIndex);
    auto categories=RenderPipelineDebugDrawCategory::None;
    if ((bool)GetInputValue(pipeline,TEXT("General"),Variant(EnumHasAnyFlags(Categories,(RenderPipelineDebugDrawCategory)1)))) categories|=(RenderPipelineDebugDrawCategory)1;
    if ((bool)GetInputValue(pipeline,TEXT("Point Lights"),Variant(EnumHasAnyFlags(Categories,(RenderPipelineDebugDrawCategory)2)))) categories|=(RenderPipelineDebugDrawCategory)2;
    if ((bool)GetInputValue(pipeline,TEXT("Spot Lights"),Variant(EnumHasAnyFlags(Categories,(RenderPipelineDebugDrawCategory)4)))) categories|=(RenderPipelineDebugDrawCategory)4;
    if ((bool)GetInputValue(pipeline,TEXT("Directional Lights"),Variant(EnumHasAnyFlags(Categories,(RenderPipelineDebugDrawCategory)8)))) categories|=(RenderPipelineDebugDrawCategory)8;
    if ((bool)GetInputValue(pipeline,TEXT("Other Lights"),Variant(EnumHasAnyFlags(Categories,(RenderPipelineDebugDrawCategory)16)))) categories|=(RenderPipelineDebugDrawCategory)16;
    if ((bool)GetInputValue(pipeline,TEXT("Untrusted Bounds"),Variant(EnumHasAnyFlags(Categories,(RenderPipelineDebugDrawCategory)32)))) categories|=(RenderPipelineDebugDrawCategory)32;
    for (uint32 bit=1;bit<=16;bit<<=1)
    {
        const auto category=(RenderPipelineDebugDrawCategory)bit;
        if (EnumHasNoneFlags(categories,category)) continue;
        const bool general=category==RenderPipelineDebugDrawCategory::General;
        const bool selected=EnumHasAnyFlags(view.View.Flags,ViewFlags::DebugDraw);
        const bool allLights=!general && EnumHasAnyFlags(view.View.Flags,ViewFlags::LightsDebug);
        if (!selected && !allLights) continue;
        void* context=GetCategoryContext(data,category);
        DebugDraw::SetContextOrigin(context,view.View.Origin);
        if (general && selected) DebugDraw::AppendContext(context,nullptr);
        DebugDraw::SetContext(context); DebugDraw::SetView(view.View);
        if (view.Task && selected) view.Task->CollectPipelineDebugDraw(view,category);
        if (allLights)
            for (auto* proxy : GetInputDataProxies(pipeline,TEXT("Objects")))
                if (auto* light=proxy ? dynamic_cast<IRenderPipelineLightDataProxy*>(proxy->GetSourceProxy()) : nullptr)
                    if (light->GetDebugCategory()==category) light->SubmitDebug(view);
        data.Primitives+=DebugDraw::GetPrimitiveCount(context);
    }
    return StageResult::Completed;
#else
    return StageResult::Skipped;
#endif
}
