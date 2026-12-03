// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineWorldResources.h"
#include "../Proxys/IRenderPipelineMeshDataProxy.h"
#include "../Proxys/IRenderPipelineGeometryDataProxy.h"
#include "Engine/Graphics/RenderContext.h"
class RenderPipeline;
struct RenderPipelineViewpoint;

/// <summary>A synchronous view of registered mesh resources. Owned per stage/view; borrowed by the shared GPU kernels.</summary>
class RenderPipelineWorldScene final : public IRenderPipelineWorldScene
{
    struct MeshEntry
    {
        uint64 ID;
        IRenderPipelineMeshDataProxy* Source;
        Transform World;
        BoundingBox Bounds;
        BoundingBox LocalBounds;
        StaticFlags Flags;
        uint64 Version;
    };
    struct Snapshot
    {
        Transform World;
        BoundingBox Bounds;
        uint64 Version;
    };
    struct GeometryEntry { uint64 ID; IRenderPipelineGeometryDataProxy* Source; };
    Array<GeometryEntry> ProceduralGeometry;
    Array<MeshEntry> Meshes;
    Dictionary<uint64, Snapshot> Previous;
    Dictionary<Guid, ShaderLightData> PreviousLights;

public:
    RenderPipelineWorldScene* Geometry = nullptr;
    RenderBuffers* Buffers = nullptr;
    RenderPipelineWorldResources Resources;
    const RenderPipelineShadowData* Shadows = nullptr;
    GPUTextureView* Sky = nullptr;
    Array<BoundingBox> DirtyBounds;
    Array<void*> DirtyObjects;
    Array<Guid> DirtyLights;
    uint32 MissingSDF = 0;
    void Build(const Array<IRenderPipelineDataProxy*>& objects, RenderContext& context);
    void TrackLights(RenderContext& context);
    void CollectSDF(GlobalSDFRenderer& renderer, const RenderContext& context, const BoundingBox& bounds, float minimumRadius) override;
    void CollectSurfaces(SurfaceAtlasRenderer& renderer, const RenderContext& context, const Vector4& positionDistance,
                         float minimumRadius) override;
    void DrawSurface(void* key, RenderContext& context) override;
    bool GetSDF(GlobalSDFRenderer::BindingData& data) const override
    {
        if (!Resources.HasSDF)
            return false;
        data = Resources.SDF;
        return true;
    }
    bool GetSurfaceAtlas(SurfaceAtlasRenderer::BindingData& data) const override
    {
        if (!Resources.HasSurfaceAtlas)
            return false;
        data = Resources.SurfaceAtlas;
        return true;
    }
    bool GetGI(DDGIRenderer::BindingData& data) const override
    {
        if (Resources.HasGI)
        {
            data = Resources.GI;
            return true;
        }
        return !DDGIRenderer::Get(Buffers, data);
    }
    GPUTextureView* GetSky() const override
    {
        return Sky;
    }
    const RenderPipelineShadowData* GetShadows() const override
    {
        return Shadows;
    }
};

/// <summary>Builds a native view without invoking scene collectors. Caller owns/returns the pooled RenderList.</summary>
bool PrepareWorldView(RenderPipeline* pipeline, const RenderPipelineViewpoint* viewpoint, RenderBuffers* buffers,
                      const RenderPipelineViewSettings* settings, RenderContext& context);
