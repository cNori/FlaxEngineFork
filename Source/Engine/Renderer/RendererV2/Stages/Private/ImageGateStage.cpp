// Copyright (c) Wojciech Figat. All rights reserved.
#include "../ImageGateStage.h"
#include "../../RenderPipeline.h"
ImageGateStage::ImageGateStage(const SpawnParams& p) : RenderPipelineStage(p) {}
void ImageGateStage::Init() { AddInput(TEXT("Color"),RenderGraphResourceType::RenderTarget,TEXT("Scene.Color")); AddOutput(TEXT("Color"),RenderGraphResourceType::RenderTarget,TEXT("Branch.Color")); }
StageResult ImageGateStage::Render(RenderPipeline* pipeline)
{
    if (!pipeline || pipeline->ActiveViewpointIndex<0) return StageResult::Failed;
    const int32 view=pipeline->ActiveViewpointIndex;
    if (view>=Outputs.Count()) Outputs.Resize(view+1);
    Outputs[view]=GetInputResource(pipeline,TEXT("Color"));
    return Outputs[view] ? StageResult::Completed : StageResult::Skipped;
}
