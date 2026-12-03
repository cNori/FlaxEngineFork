// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "DebugDrawDataStage.h"

/// <summary>Batches two primitive submissions, then conservatively culls their CPU geometry for one view.</summary>
API_CLASS() class FLAXENGINE_API DebugDrawCullStage : public DebugDrawDataStage
{
    DECLARE_SCRIPTING_TYPE(DebugDrawCullStage);
public:
    void Init() override;
    StageResult Render(RenderPipeline* pipeline) override;
    bool IsInputOptional(const String& name) const override { return name==TEXT("A") || name==TEXT("B"); }
};
