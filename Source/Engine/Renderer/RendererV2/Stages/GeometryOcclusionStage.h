// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
#include "../RendererTypes/VolumeVisibilityQueries.h"
#include "../RendererTypes/RenderPipelineGeometryVisibility.h"
struct GeometryOcclusionView;
/// <summary>Draws current opaque depth for all geometry providers and tests opaque/transparent object bounds on the GPU.</summary>
API_CLASS() class FLAXENGINE_API GeometryOcclusionStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(GeometryOcclusionStage);
    Array<GeometryOcclusionView*> Storage;
    Array<GeometryOcclusionView*> Views;
    VolumeVisibilityQueries Queries;
    uint32 TestedObjects = 0;
    uint32 UntrustedObjects = 0;
public:
    /// <summary>Enables the additional current-frame depth prepass and geometry queries. Off only prepares the shared raster viewpoint.</summary>
    API_FIELD() bool CullGeometry = true;
    ~GeometryOcclusionStage() override;
    void Configure(const String& settings) override;
    void Init() override;
    void OnBeginFrame(RenderPipeline* pipeline) override;
    StageResult Render(RenderPipeline* pipeline) override;
    const RenderPipelineGeometryVisibility* GetOutputGeometryVisibility(const String& name, int32 index) const override;
    const RenderPipelineViewpoint* GetOutputViewpoint(const String& name, int32 index) const override;
    GPUResource* GetOutputGPUResource(const String& name, int32 index) const override;
    API_PROPERTY() uint32 GetTestedObjects() const { return TestedObjects; }
    API_PROPERTY() uint32 GetUntrustedObjects() const { return UntrustedObjects; }
};
