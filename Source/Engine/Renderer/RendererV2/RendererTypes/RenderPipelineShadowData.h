// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Graphics/DynamicBuffer.h"
#include "Engine/Core/Collections/Dictionary.h"
#include "Engine/Core/Types/Guid.h"
#include "Engine/Core/Math/Matrix.h"
#include "Engine/Core/Math/Vector3.h"
class GPUTexture;
class GPUBuffer;
class VolumeShadowRenderer;

/// <summary>A uniform tile-size atlas, owned by the producing shadow stage.</summary>
struct RenderPipelineShadowAtlas
{
    int32 Resolution = 0;
    GPUTexture* Texture = nullptr;
};

/// <summary>Per-view shadow atlas and Flax-compatible packed projections. Owned by ShadowStage.</summary>
struct FLAXENGINE_API RenderPipelineShadowData
{
    // Borrowed debug selection; lighting resolves its atlas independently for each light.
    GPUTexture* Atlas = nullptr;
    GPUBuffer* DebugAllocationMask = nullptr;
    Array<RenderPipelineShadowAtlas> Atlases;
    Dictionary<Guid, GPUTexture*> LightAtlases;
    DynamicTypedBuffer Projections;
    Dictionary<Guid, uint32> LightAddresses;
    Vector3 Origin = Vector3::Zero;
    Matrix ViewProjection = Matrix::Identity;
    int32 Quality = 0;
    bool Valid = false;
    VolumeShadowRenderer* VolumeShadows = nullptr;
    RenderPipelineShadowData();
    ~RenderPipelineShadowData();
    NON_COPYABLE(RenderPipelineShadowData);
};
