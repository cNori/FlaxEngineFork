// Copyright (c) Wojciech Figat. All rights reserved.

#pragma once

#include "RenderPipelineStage.h"
#include "../RendererTypes/RenderPipelineViewpoint.h"

/// <summary>Converts filtered cameras into view data for compositor dispatch.</summary>
/// <remarks>Results remain valid until the next Render or stage destruction.</remarks>
API_CLASS() class FLAXENGINE_API CameraToViewpointStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(CameraToViewpointStage);

    Array<RenderPipelineViewpoint*> Viewpoints;
    void ClearResults();

public:
    ~CameraToViewpointStage() override;

    void Init() override;
    StageResult Render(RenderPipeline* pipeline) override;
    int32 GetViewpointCount() const override { return Viewpoints.Count(); }
    const Array<RenderPipelineViewpoint*>& GetViewpoints() const { return Viewpoints; }
    const RenderPipelineViewpoint* GetOutputViewpoint(const String& name, int32 viewpointIndex) const override;
};
