// Copyright (c) Wojciech Figat. All rights reserved.

#pragma once

#include "RenderPipelineStage.h"
#include "Engine/Scripting/ScriptingObjectReference.h"
#include "../Proxys/IRenderPipelineDataProxy.h"

/// <summary>Produces view-relative proxies using the pipeline's runtime origin shift.</summary>
/// <remarks>Output proxies are owned by the stage and remain valid until its next Render or destruction.</remarks>
API_CLASS() class FLAXENGINE_API WorldWarpStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(WorldWarpStage);

    Array<IRenderPipelineDataProxy*> WarpedProxies;
    void ClearResults();
    ScriptingObjectReference<RenderPipeline> TransformOwner;

public:
    ~WorldWarpStage() override;

    void Init() override;
    StageResult Render(RenderPipeline* pipeline) override;
    GPUResource* GetOutputGPUResource(const String& name, int32 viewpointIndex) const override;
    Array<IRenderPipelineDataProxy*> GetOutputDataProxies(const String& name) const override;

    /// <summary>Returns the stage's borrowed view-relative proxies.</summary>
    const Array<IRenderPipelineDataProxy*>& GetWarpedProxies() const { return WarpedProxies; }
};
