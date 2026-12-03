// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
/// <summary>Compares a scalar input and supplies the boolean Enable pin of a branch.</summary>
API_ENUM() enum class RenderPipelineComparison { Equal, NotEqual, Less, LessOrEqual, Greater, GreaterOrEqual, MatchAny };
API_CLASS() class FLAXENGINE_API EnableIfStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(EnableIfStage);
    bool Result=false;
public:
    API_FIELD() RenderGraphResourceType ValueType=RenderGraphResourceType::Boolean;
    API_FIELD() RenderPipelineComparison Comparison=RenderPipelineComparison::Equal;
    API_FIELD() float CompareValue=1;
    API_FIELD() Array<int32> MatchValues;
    void Configure(const String& settings) override;
    void Init() override;
    StageResult Render(RenderPipeline* pipeline) override;
    Variant GetOutputValue(const String& name) const override { return name==TEXT("Result") ? Variant(Result) : Variant(); }
};
