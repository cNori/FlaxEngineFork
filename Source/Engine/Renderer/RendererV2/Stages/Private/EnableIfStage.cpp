// Copyright (c) Wojciech Figat. All rights reserved.
#include "../EnableIfStage.h"
#include "Engine/Serialization/JsonTools.h"
#include <cmath>
EnableIfStage::EnableIfStage(const SpawnParams& p) : RenderPipelineStage(p) {}
void EnableIfStage::Configure(const String& settings)
{
    if (settings.IsEmpty()) return;
    JsonTools::Document json; json.Parse(StringAnsi(settings).Get()); if (json.HasParseError() || !json.IsObject()) return;
    ValueType=(RenderGraphResourceType)JsonTools::GetInt(json,"ValueType",(int32)ValueType);
    Comparison=(RenderPipelineComparison)JsonTools::GetInt(json,"Comparison",(int32)Comparison);
    CompareValue=JsonTools::GetFloat(json,"CompareValue",CompareValue);
    const auto values = json.FindMember("MatchValues");
    if (values != json.MemberEnd())
    {
        const JsonTools::Value* array = &values->value;
        // Managed graph settings can include collection type metadata.
        if (array->IsObject())
        {
            const auto items = array->FindMember("$values");
            array = items != array->MemberEnd() ? &items->value : nullptr;
        }
        if (array && array->IsArray())
        {
            MatchValues.Clear();
            for (const auto& value : array->GetArray())
                if (value.IsInt())
                    MatchValues.Add(value.GetInt());
        }
    }
}
void EnableIfStage::Init()
{
    if (ValueType!=RenderGraphResourceType::Boolean && ValueType!=RenderGraphResourceType::Integer && ValueType!=RenderGraphResourceType::Float) ValueType=RenderGraphResourceType::Boolean;
    AddInput(TEXT("Value"),ValueType,TEXT("Parameter.Value")); AddOutput(TEXT("Result"),RenderGraphResourceType::Boolean,TEXT("Condition.Result"));
}
StageResult EnableIfStage::Render(RenderPipeline* pipeline)
{
    const Variant input=GetInputValue(pipeline,TEXT("Value"),Variant(false));
    const double value=(double)input;
    if (input.Type.Type==VariantType::Null || !std::isfinite(value) || !std::isfinite(CompareValue)) return StageResult::Skipped;
    switch (Comparison)
    {
    case RenderPipelineComparison::Equal: Result=value==CompareValue; break;
    case RenderPipelineComparison::NotEqual: Result=value!=CompareValue; break;
    case RenderPipelineComparison::Less: Result=value<CompareValue; break;
    case RenderPipelineComparison::LessOrEqual: Result=value<=CompareValue; break;
    case RenderPipelineComparison::Greater: Result=value>CompareValue; break;
    case RenderPipelineComparison::GreaterOrEqual: Result=value>=CompareValue; break;
    case RenderPipelineComparison::MatchAny: Result=value>=MIN_int32 && value<=MAX_int32 && value==Math::Floor(value) && MatchValues.Contains((int32)value); break;
    default: return StageResult::Failed;
    }
    return StageResult::Completed;
}
