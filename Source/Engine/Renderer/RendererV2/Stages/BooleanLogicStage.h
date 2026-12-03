// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
/// <summary>Combines two boolean conditions without drawing.</summary>
API_CLASS() class FLAXENGINE_API BooleanLogicStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(BooleanLogicStage);
    bool Result=false;
public:
    API_FIELD() bool RequireAll=false;
    void Configure(const String& settings) override;
    void Init() override;
    StageResult Render(RenderPipeline* pipeline) override;
    bool IsInputOptional(const String& name) const override { return name==TEXT("A") || name==TEXT("B"); }
    Variant GetOutputValue(const String& name) const override { return name==TEXT("Result") ? Variant(Result) : Variant(); }
};
