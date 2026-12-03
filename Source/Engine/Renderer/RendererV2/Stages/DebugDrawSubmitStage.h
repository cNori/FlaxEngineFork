// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "DebugDrawDataStage.h"

/// <summary>Collects editor wire/shape submissions on the CPU without issuing GPU drawing.</summary>
API_CLASS() class FLAXENGINE_API DebugDrawSubmitStage : public DebugDrawDataStage
{
    DECLARE_SCRIPTING_TYPE(DebugDrawSubmitStage);
public:
    /// <summary>Select light shapes independently from general debug drawing.</summary>
    API_FIELD() RenderPipelineDebugDrawCategory Categories = RenderPipelineDebugDrawCategory::General | RenderPipelineDebugDrawCategory::AllLights;
    void Configure(const String& settings) override;
    void Init() override;
    StageResult Render(RenderPipeline* pipeline) override;
};
