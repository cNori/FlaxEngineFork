// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "IRenderPipelineDataProxy.h"
#include "Engine/Core/Types/Guid.h"
class ISkyRenderer;
struct RenderContext;
/// <summary>Provides a prepared sky material/atmosphere renderer without collecting the scene.</summary>
class IRenderPipelineSkyDataProxy : public IRenderPipelineDataProxy
{
public:
    StringView GetTypeID() const override { return TEXT("Sky"); }
    virtual ISkyRenderer* PrepareSky(RenderContext& context) = 0;
    virtual Guid GetSkyID() const = 0;
    virtual bool UseFrustumBounds() const { return false; }
};
