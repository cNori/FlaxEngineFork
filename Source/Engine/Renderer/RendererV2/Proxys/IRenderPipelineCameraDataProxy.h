// Copyright (c) Wojciech Figat. All rights reserved.

#pragma once

#include "IRenderPipelineDataProxy.h"

struct Matrix;
struct Viewport;
struct LayersMask;

/// <summary>Camera data consumed by the viewpoint conversion stage.</summary>
class IRenderPipelineCameraDataProxy : public IRenderPipelineDataProxy
{
public:
    StringView GetTypeID() const override { return TEXT("Camera"); }

    /// <summary>Returns the camera's projection and viewport for this frame.</summary>
    virtual bool TryGetVolumeSettings(Vector3& position, LayersMask& mask) const { return false; }
    virtual bool TryGetProjection(Matrix& projection, Viewport& viewport) const = 0;
};
