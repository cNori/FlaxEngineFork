// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
#include "../RendererTypes/RenderPipelineDebugDrawData.h"

/// <summary>Owns reusable CPU primitive storage for graph stages. No GPU work happens here.</summary>
API_CLASS(Abstract) class FLAXENGINE_API DebugDrawDataStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(DebugDrawDataStage);
protected:
    Array<RenderPipelineDebugDrawData> Views;
    RenderPipelineDebugDrawData& ResetView(int32 view);
    void* GetCategoryContext(RenderPipelineDebugDrawData& data, RenderPipelineDebugDrawCategory category);
public:
    ~DebugDrawDataStage() override;
    void OnBeginFrame(RenderPipeline* pipeline) override;
    const RenderPipelineDebugDrawData* GetOutputDebugDrawData(const String& name,int32 view) const override;
};
