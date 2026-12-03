// Copyright (c) Wojciech Figat. All rights reserved.
#include "../BatchStage.h"
#include "../../RenderPipeline.h"
#include "../../RendererTypes/RenderPipelineDrawCommands.h"
#include "Engine/Renderer/RenderList.h"
BatchStage::BatchStage(const SpawnParams& params) : RenderPipelineStage(params) {}
void BatchStage::Init()
{
    AddInput(TEXT("Selected Geometry"), RenderGraphResourceType::SelectedGeometry, TEXT("Geometry.Selected"));
    AddOutput(TEXT("Batches"), RenderGraphResourceType::DrawBatches, TEXT("Geometry.Batches"));
}
void BatchStage::OnBeginFrame(RenderPipeline*) { Views.Clear(); }
StageResult BatchStage::Render(RenderPipeline* pipeline)
{
    const int32 index = pipeline ? pipeline->ActiveViewpointIndex : -1;
    auto* commands = GetInputDrawCommands(pipeline, TEXT("Selected Geometry"));
    if (index < 0 || !commands || !commands->Context.List) return StageResult::Failed;
    auto& context = commands->Context;
    if (!commands->Batched)
    {
        const auto originalPass = context.View.Pass;
        if (commands->Forward)
        {
            context.View.Pass = DrawPass::Distortion;
            context.List->SortDrawCalls(context, false, DrawCallsListType::Distortion, DrawPass::Distortion);
            context.View.Pass = DrawPass::Forward;
            context.List->SortDrawCalls(context, true, DrawCallsListType::Forward, DrawPass::Forward);
        }
        else
        {
            context.View.Pass = DrawPass::GBuffer;
            context.List->SortDrawCalls(context, false, DrawCallsListType::GBuffer, DrawPass::GBuffer);
            context.List->SortDrawCalls(context, false, DrawCallsListType::GBufferNoDecals, DrawPass::GBuffer);
            context.View.Pass = DrawPass::MotionVectors;
            context.List->SortDrawCalls(context, false, DrawCallsListType::MotionVectors, DrawPass::MotionVectors);
        }
        context.View.Pass = originalPass;
        commands->Batched = true;
    }
    while (index >= Views.Count()) Views.Add(nullptr);
    Views[index] = commands;
    return StageResult::Completed;
}
RenderPipelineDrawCommands* BatchStage::GetOutputDrawCommands(const String& name, int32 view) const
{
    return name == TEXT("Batches") && view >= 0 && view < Views.Count() ? Views[view] : nullptr;
}
