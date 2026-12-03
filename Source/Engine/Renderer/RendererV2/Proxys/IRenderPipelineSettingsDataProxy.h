// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "IRenderPipelineDataProxy.h"
struct RenderContext;
class IFogRenderer;
/// <summary>Appends volume blend metadata for a camera; never draws scene geometry.</summary>
class IRenderPipelineSettingsDataProxy : public IRenderPipelineDataProxy
{
public:
    StringView GetTypeID() const override
    {
        return TEXT("PostFxVolume");
    }
    virtual void AppendSettings(RenderContext& context) const = 0;
};
/// <summary>Provides the existing fog model's CPU parameters. The pipeline owns all GPU fog work.</summary>
class IRenderPipelineFogDataProxy : public IRenderPipelineDataProxy
{
public:
    StringView GetTypeID() const override
    {
        return TEXT("Fog");
    }
    virtual IFogRenderer* GetFog() const = 0;
};
