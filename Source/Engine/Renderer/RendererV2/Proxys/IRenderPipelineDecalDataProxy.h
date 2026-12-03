// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "IRenderPipelineDataProxy.h"
struct RenderContext;
/// <summary>Submits a registered decal into an explicit decal stage.</summary>
class IRenderPipelineDecalDataProxy : public IRenderPipelineDataProxy
{
public:
    StringView GetTypeID() const override { return TEXT("Decal"); }
    virtual void SubmitDecal(RenderContext& context) = 0;
};
