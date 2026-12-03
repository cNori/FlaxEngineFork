// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
struct RenderPipelineShadowData;
struct ShadowStageView;
class GPUPipelineState;

/// <summary>Renders registered mesh casters into directional cascades and local-light shadow atlas tiles.</summary>
API_CLASS() class FLAXENGINE_API ShadowStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(ShadowStage);
    Array<ShadowStageView*> CachedViews;
    Array<RenderPipelineShadowData*> Views;
    uint32 ShadowedLights = 0;
    uint32 DrawnMeshes = 0;
    uint32 Tiles = 0;
    uint32 DroppedLights = 0;
    uint32 LayoutChanges = 0;
    uint32 ResolutionChanges = 0;
    uint32 DistanceCulledLights = 0;
    uint32 AllocationFailures = 0;
    float AtlasOccupancy = 0;
    GPUPipelineState* DepthReduceState = nullptr;
    uint32 DepthTransfers = 0;
    uint32 CachedLights = 0;
    uint32 UpdatedDistantLights = 0;
    uint32 FrustumCulledLights = 0;
    uint32 CulledPointFaces = 0;
    uint32 CopiedPointFaces = 0;
    uint32 DrawnPointFaces = 0;
    uint32 VolumeShadowCasters = 0;
    uint32 DroppedVolumeShadowCasters = 0;

public:
    /// <summary>Material volume density fields captured for the last rendered view.</summary>
    API_PROPERTY() uint32 GetVolumeShadowCasters() const { return VolumeShadowCasters; }
    /// <summary>Eligible volume casters excluded by the resident field budget.</summary>
    API_PROPERTY() uint32 GetDroppedVolumeShadowCasters() const { return DroppedVolumeShadowCasters; }
    /// <summary>Allow bounded material volumes to attenuate direct light.</summary>
    API_FIELD() bool VolumetricShadows = true;
    /// <summary>World-aligned density cells per volume axis (16 to 64).</summary>
    API_FIELD() int32 VolumeShadowResolution = 32;
    /// <summary>Samples within each intersected volume along a light ray (4 to 64).</summary>
    API_FIELD() int32 VolumeShadowSamples = 16;
    /// <summary>Maximum resident volume shadow casters for this view (0 to 32).</summary>
    API_FIELD() int32 MaxVolumeShadowCasters = 16;
    /// <summary>Maximum distance from the camera to a volume caster, in centimeters.</summary>
    API_FIELD() float VolumeShadowDistance = 10000;
    /// <summary>Local shadow lights rejected by the view frustum before slice allocation or drawing.</summary>
    API_PROPERTY() uint32 GetFrustumCulledLights() const { return FrustumCulledLights; }
    /// <summary>Point-light faces outside the view's receiving volume, skipped before clearing, copying or drawing.</summary>
    API_PROPERTY() uint32 GetCulledPointFaces() const { return CulledPointFaces; }
    API_PROPERTY() uint32 GetCopiedPointFaces() const { return CopiedPointFaces; }
    API_PROPERTY() uint32 GetDrawnPointFaces() const { return DrawnPointFaces; }
    /// <summary>Apply each point/spot light's camera-distance shadow cutoff and fade. Disable to retain distant shadows when they fit in
    /// the atlas.</summary>
    API_FIELD() bool UseLightShadowDistance = true;
    /// <summary>Retain distant local shadow maps and refresh one stationary light per rendered view. New or moved light projections update
    /// immediately.</summary>
    API_FIELD() bool CacheDistantShadows = false;
    /// <summary>Distance in centimeters beyond a local light's influence sphere at which it switches to 64x64 cached maps. Uses 10 percent
    /// hysteresis.</summary>
    API_FIELD() float DistantShadowDistance = 2500.0f;
    /// <summary>Number of lights whose depth maps were reused during the last rendered view.</summary>
    API_PROPERTY() uint32 GetCachedLights() const
    {
        return CachedLights;
    }
    /// <summary>Number of distant lights actually redrawn, including required new or moved projections.</summary>
    API_PROPERTY() uint32 GetUpdatedDistantLights() const
    {
        return UpdatedDistantLights;
    }
    /// <summary>Resolution of the atlas shown by the Atlas output. Zero selects the highest active resolution.</summary>
    API_FIELD() int32 DebugAtlasResolution = 0;
    /// <summary>Zero-based page within the selected atlas resolution.</summary>
    API_FIELD() int32 DebugAtlasPage = 0;
    /// <summary>Number of lights transferred to a smaller atlas without redrawing geometry.</summary>
    API_PROPERTY() uint32 GetDepthTransfers() const
    {
        return DepthTransfers;
    }
    ~ShadowStage() override;
    void Configure(const String& settings) override;
    void Init() override;
    void OnBeginFrame(RenderPipeline* pipeline) override;
    StageResult Render(RenderPipeline* pipeline) override;
    RenderPipelineShadowData* GetOutputShadows(const String& name, int32 viewpointIndex) const override;
    GPUResource* GetOutputGPUResource(const String& name, int32 viewpointIndex) const override;
    /// <summary>Number of allocation changes for the last rendered view. Depth maps still update every render.</summary>
    API_PROPERTY() uint32 GetLayoutChanges() const
    {
        return LayoutChanges;
    }
    API_PROPERTY() uint32 GetResolutionChanges() const
    {
        return ResolutionChanges;
    }
    API_PROPERTY() uint32 GetShadowedLights() const
    {
        return ShadowedLights;
    }
    API_PROPERTY() uint32 GetDrawnMeshes() const
    {
        return DrawnMeshes;
    }
    API_PROPERTY() uint32 GetTiles() const
    {
        return Tiles;
    }
    /// <summary>Eligible local lights rejected by their shadow-distance setting before allocation.</summary>
    API_PROPERTY() uint32 GetDistanceCulledLights() const
    {
        return DistanceCulledLights;
    }
    /// <summary>Lights which could not obtain even the minimum atlas allocation.</summary>
    API_PROPERTY() uint32 GetAllocationFailures() const
    {
        return AllocationFailures;
    }
    /// <summary>Fraction of the atlas reserved by active and temporarily retained allocations, independent of depth color.</summary>
    API_PROPERTY() float GetAtlasOccupancy() const
    {
        return AtlasOccupancy;
    }
    API_PROPERTY() uint32 GetDroppedLights() const
    {
        return DroppedLights;
    }
};
