// Copyright (c) Wojciech Figat. All rights reserved.

#pragma once

#include "RenderPipelineStage.h"

/// <summary>Combines proxy inputs in order, keeping each proxy pointer once.</summary>
API_CLASS() class FLAXENGINE_API CombineStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(CombineStage);

    Array<IRenderPipelineDataProxy*> CombinedProxies;

public:
    void Init() override;
    StageResult Render(RenderPipeline* pipeline) override;
    Array<IRenderPipelineDataProxy*> GetOutputDataProxies(const String& name) const override;
};
