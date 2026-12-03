// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
#include "../RendererTypes/AmbientOcclusionRenderer.h"

/// <summary>Applies profile-controlled screen-space AO to the material AO attachment before lighting.</summary>
API_CLASS() class FLAXENGINE_API AmbientOcclusionStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(AmbientOcclusionStage);
    AmbientOcclusionRenderer Kernel;
    Array<RenderBuffers*> Views;
    bool Initialized = false;
    uint32 AppliedViews = 0;
public:
    ~AmbientOcclusionStage() override;
    void Init() override;
    void OnBeginFrame(RenderPipeline*) override;
    StageResult Render(RenderPipeline*) override;
    RenderBuffers* GetOutputRenderBuffers(const String& name, int32 view) const override;
    /// <summary>Views on which this stage applied SSAO during the current frame.</summary>
    API_PROPERTY() uint32 GetAppliedViews() const { return AppliedViews; }
};
