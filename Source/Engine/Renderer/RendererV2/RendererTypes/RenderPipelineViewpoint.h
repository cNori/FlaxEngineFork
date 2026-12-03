// Copyright (c) Wojciech Figat. All rights reserved.

#pragma once

#include "Engine/Core/Math/BoundingFrustum.h"
#include "Engine/Core/Math/Viewport.h"
#include "Engine/Core/Types/LayersMask.h"

class IRenderPipelineWorldTransform;

/// <summary>A camera view produced for compositor execution.</summary>
/// <remarks>Owned by CameraToViewpointStage. Origin retains the camera's native coordinate representation.</remarks>
struct RenderPipelineViewpoint
{
    IRenderPipelineWorldTransform* Origin = nullptr;
    Vector3 VolumePosition = Vector3::Zero;
    LayersMask VolumeLayerMask;
    bool HasVolumeSettings = false;

    Matrix View;
    Matrix Projection;
    BoundingFrustum Frustum;
    ::Viewport Viewport;
    // Raster projection may be jittered; Frustum remains stable for CPU culling.
    Matrix PreviousViewProjection = Matrix::Identity;
    Vector3 PreviousOrigin = Vector3::Zero;
    Float4 TemporalJitter = Float4::Zero;
    bool RasterPrepared = false;
    Matrix NonJitteredProjection = Matrix::Identity;
    bool TemporalAA = false;
    bool MotionVectors = false;
    bool ResetTemporalHistory = true;
};
