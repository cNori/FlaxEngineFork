// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "GlobalSDFRenderer.h"
#include "SurfaceAtlasRenderer.h"
#include "DDGIRenderer.h"
struct RenderContext;
struct RenderPipelineShadowData;

/// <summary>Explicit geometry and world-resource inputs for the shared GPU algorithms. No scene collection is performed.</summary>
class IRenderPipelineWorldScene
{
public:
    virtual ~IRenderPipelineWorldScene() = default;
    virtual void CollectSDF(GlobalSDFRenderer& renderer, const RenderContext& context, const BoundingBox& bounds, float minimumRadius) = 0;
    virtual void CollectSurfaces(SurfaceAtlasRenderer& renderer, const RenderContext& context, const Vector4& positionDistance,
                                 float minimumRadius) = 0;
    virtual void DrawSurface(void* key, RenderContext& context) = 0;
    virtual bool GetSDF(GlobalSDFRenderer::BindingData& data) const = 0;
    virtual bool GetSurfaceAtlas(SurfaceAtlasRenderer::BindingData& data) const = 0;
    virtual bool GetGI(DDGIRenderer::BindingData& data) const = 0;
    virtual GPUTextureView* GetSky() const = 0;
    virtual const RenderPipelineShadowData* GetShadows() const = 0;
};
