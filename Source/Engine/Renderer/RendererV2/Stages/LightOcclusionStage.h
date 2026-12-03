// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"

/// <summary>Frustum-only light selection. The type name is retained for saved compositor compatibility.</summary>
/// <remarks>Unknown/global influence bounds remain visible. No depth tests, GPU queries or readbacks.</remarks>
API_CLASS() class FLAXENGINE_API LightOcclusionStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(LightOcclusionStage);
    Array<IRenderPipelineDataProxy*> Visible;
    Array<IRenderPipelineDataProxy*> Culled;
    Array<IRenderPipelineDataProxy*> Untrusted;
    uint32 TestedLights = 0;
public:
    void Init() override;
    StageResult Render(RenderPipeline* pipeline) override;
    Array<IRenderPipelineDataProxy*> GetOutputDataProxies(const String& name) const override;
    API_PROPERTY() uint32 GetTestedLights() const { return TestedLights; }
    API_PROPERTY() uint32 GetFrustumCulledLights() const { return Culled.Count(); }
    API_PROPERTY() uint32 GetBoundsCulledLights() const { return Culled.Count(); }
    API_PROPERTY() uint32 GetConservativeLights() const { return Untrusted.Count(); }
    API_PROPERTY() uint32 GetSubmittedLights() const { return Visible.Count(); }
};
