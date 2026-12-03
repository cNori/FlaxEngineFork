// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Content/AssetReference.h"
#include "Engine/Graphics/DynamicBuffer.h"
#include "Engine/Core/Math/BoundingBox.h"
class Shader;
class GPUPipelineState;
class GPUTexture;
struct RenderPipelineViewpoint;
/// <summary>Rasterizes conservative boxes against current opaque depth without changing that depth.</summary>
class VolumeVisibilityQueries
{
    AssetReference<Shader> ShaderAsset;
    DynamicVertexBuffer Vertices;
    GPUBuffer* Indices = nullptr;
    GPUPipelineState* State = nullptr;
#if COMPILE_WITH_DEV_ENV
    void OnShaderReloading(Asset* asset);
#endif
public:
    VolumeVisibilityQueries();
    ~VolumeVisibilityQueries();
    bool Draw(GPUTexture* depth, const RenderPipelineViewpoint& view, const Array<BoundingBox>& boxes, Array<uint64>& queries);
};
