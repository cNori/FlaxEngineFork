// Copyright (c) Wojciech Figat. All rights reserved.

#pragma once

#include "RenderPipelineStage.h"

/// <summary>Splits proxies into those matching an exact type ID and all remaining proxies.</summary>
API_CLASS() class FLAXENGINE_API FilterStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(FilterStage);

    Array<IRenderPipelineDataProxy*> FilteredProxies;
    Array<IRenderPipelineDataProxy*> RemainingProxies;

public:
    /// <summary>The exact GetTypeID value to select, for example Camera or Mesh.</summary>
    API_FIELD() String TypeID = TEXT("Mesh");

    void Init() override;
    StageResult Render(RenderPipeline* pipeline) override;
    Array<IRenderPipelineDataProxy*> GetOutputDataProxies(const String& name) const override;
};
