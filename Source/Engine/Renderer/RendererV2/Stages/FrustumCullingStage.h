// Copyright (c) Wojciech Figat. All rights reserved.

#pragma once

#include "RenderPipelineStage.h"

/// <summary>Partitions warped proxies using the current view's frustum.</summary>
/// <remarks>Outputs borrow input proxies and are valid until the upstream stage reruns or the proxies are destroyed.</remarks>
API_CLASS() class FLAXENGINE_API FrustumCullingStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(FrustumCullingStage);

    Array<IRenderPipelineDataProxy*> VisibleProxies;
    Array<IRenderPipelineDataProxy*> CulledProxies;
    Array<IRenderPipelineDataProxy*> UntrustedProxies;

public:
    void Init() override;
    StageResult Render(RenderPipeline* pipeline) override;
    Array<IRenderPipelineDataProxy*> GetOutputDataProxies(const String& name) const override;

    const Array<IRenderPipelineDataProxy*>& GetVisibleProxies() const { return VisibleProxies; }
    const Array<IRenderPipelineDataProxy*>& GetCulledProxies() const { return CulledProxies; }

    /// <summary>Objects whose bounds could not establish visibility. Downstream stages should draw these conservatively.</summary>
    const Array<IRenderPipelineDataProxy*>& GetUntrustedProxies() const { return UntrustedProxies; }
};
