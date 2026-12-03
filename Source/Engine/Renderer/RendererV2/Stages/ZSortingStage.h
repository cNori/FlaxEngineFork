// Copyright (c) Wojciech Figat. All rights reserved.

#pragma once

#include "RenderPipelineStage.h"

/// <summary>Orders view-relative proxies by their transform origin's camera-space Z.</summary>
API_CLASS() class FLAXENGINE_API ZSortingStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(ZSortingStage);

    struct SortEntry
    {
        IRenderPipelineDataProxy* Proxy;
        double Depth;
    };

    Array<SortEntry> Entries;
    Array<IRenderPipelineDataProxy*> SortedObjects;
    Array<IRenderPipelineDataProxy*> UntrustedObjects;

public:
    /// <summary>Enable for far-to-near sorting. The default is near-to-far.</summary>
    API_FIELD() bool BackToFront = false;

    void Init() override;
    StageResult Render(RenderPipeline* pipeline) override;
    Array<IRenderPipelineDataProxy*> GetOutputDataProxies(const String& name) const override;

    const Array<IRenderPipelineDataProxy*>& GetSortedObjects() const { return SortedObjects; }
    const Array<IRenderPipelineDataProxy*>& GetUntrustedObjects() const { return UntrustedObjects; }
};
