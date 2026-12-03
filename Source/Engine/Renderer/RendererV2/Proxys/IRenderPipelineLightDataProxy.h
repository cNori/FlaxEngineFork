// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "IRenderPipelineDataProxy.h"
#include "../RendererTypes/RenderPipelineDebugDrawData.h"
struct RenderContext;

/// <summary>Provides light data for the Flax lighting backend without invoking scene collectors.</summary>
class IRenderPipelineLightDataProxy : public IRenderPipelineDataProxy
{
public:
    StringView GetTypeID() const override { return TEXT("Lights"); }
    virtual RenderPipelineDebugDrawCategory GetDebugCategory() const { return RenderPipelineDebugDrawCategory::OtherLights; }
    virtual void SubmitDebug(RenderContext& context) const {}
    /// <summary>Optional conservative finite influence bounds for cheap frustum rejection before collecting light data.
    /// Return null for directional/global lights or when conservative influence bounds are unavailable.
    /// Borrowed from the proxy; excludes the view-dependent fog halo added by the culling stage.</summary>
    virtual IRenderPipelineWorldBounds* GetInfluenceBounds() { return nullptr; }
    virtual void AppendLightData(RenderContext& context) const = 0;
};
