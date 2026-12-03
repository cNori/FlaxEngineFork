// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "IRenderPipelineDataProxy.h"
struct RenderContext;
struct RenderEnvironmentProbeData;

/// <summary>Provides influence data and a borrowed reflection cubemap. Capture is queued separately.</summary>
class IRenderPipelineReflectionProbeDataProxy : public IRenderPipelineDataProxy
{
public:
    StringView GetTypeID() const override
    {
        return TEXT("EnvironmentProbe");
    }
    /// <summary>Queues a realtime refresh. Called only by main-view stages, never recursively during capture.</summary>
    virtual void RequestCapture() const {}
    virtual bool GetProbeData(const RenderContext& context, RenderEnvironmentProbeData& data) const = 0;
};
