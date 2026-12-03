// Copyright (c) Wojciech Figat. All rights reserved.
#include "../BooleanLogicStage.h"
#include "Engine/Serialization/JsonTools.h"
BooleanLogicStage::BooleanLogicStage(const SpawnParams& p) : RenderPipelineStage(p) {}
void BooleanLogicStage::Configure(const String& settings)
{
    if (settings.IsEmpty()) return;
    JsonTools::Document json; json.Parse(StringAnsi(settings).Get());
    if (!json.HasParseError() && json.IsObject()) RequireAll=JsonTools::GetBool(json,"RequireAll",RequireAll);
}
void BooleanLogicStage::Init()
{
    AddInput(TEXT("A"),RenderGraphResourceType::Boolean,TEXT("Condition.A")); AddInput(TEXT("B"),RenderGraphResourceType::Boolean,TEXT("Condition.B"));
    AddOutput(TEXT("Result"),RenderGraphResourceType::Boolean,TEXT("Condition.Result"));
}
StageResult BooleanLogicStage::Render(RenderPipeline* pipeline)
{
    const bool a=(bool)GetInputValue(pipeline,TEXT("A"),Variant(false)), b=(bool)GetInputValue(pipeline,TEXT("B"),Variant(false));
    Result=RequireAll ? a&&b : a||b; return StageResult::Completed;
}
