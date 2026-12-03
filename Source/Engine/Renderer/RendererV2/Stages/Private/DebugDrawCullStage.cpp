// Copyright (c) Wojciech Figat. All rights reserved.
#include "../DebugDrawCullStage.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/RPFlaxSpatialData.h"
#include "../../RendererTypes/RenderPipelineViewpoint.h"
#include "Engine/Debug/DebugDraw.h"

DebugDrawCullStage::DebugDrawCullStage(const SpawnParams& p) : DebugDrawDataStage(p) {}
void DebugDrawCullStage::Init()
{
    AddInput(TEXT("A"),RenderGraphResourceType::DebugDraw,TEXT("Editor.Primitives"));
    AddInput(TEXT("B"),RenderGraphResourceType::DebugDraw,TEXT("Editor.OtherPrimitives"));
    AddInput(TEXT("Viewpoint"),RenderGraphResourceType::Viewpoint,TEXT("View.Viewpoint"));
    AddOutput(TEXT("Primitives"),RenderGraphResourceType::DebugDraw,TEXT("Editor.VisiblePrimitives"));
}
StageResult DebugDrawCullStage::Render(RenderPipeline* pipeline)
{
    if (!pipeline || !pipeline->IsEditorWorld()) return StageResult::Skipped;
#if USE_EDITOR && COMPILE_WITH_DEBUG_DRAW
    const auto* viewpoint = GetInputViewpoint(pipeline,TEXT("Viewpoint"));
    const auto* origin = viewpoint ? dynamic_cast<const RPFlaxTransform*>(viewpoint->Origin) : nullptr;
    if (!origin) return StageResult::Failed;
    auto& output = ResetView(pipeline->ActiveViewpointIndex);
    for (const auto& port : GetInputs())
        if (const auto* input=GetInputDebugDrawData(pipeline,port.Name))
            for (const auto& batch : input->Batches)
            {
                void* target=GetCategoryContext(output,batch.Category);
                DebugDraw::SetContextOrigin(target,origin->Value.Translation);
                DebugDraw::AppendContext(target,batch.Context);
            }
    for (auto& batch : output.Batches)
    {
        output.Culled+=DebugDraw::CullContext(batch.Context,viewpoint->Frustum,origin->Value.Translation);
        output.Primitives+=DebugDraw::GetPrimitiveCount(batch.Context);
    }
    return StageResult::Completed;
#else
    return StageResult::Skipped;
#endif
}
