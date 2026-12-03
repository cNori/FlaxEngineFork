// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Graphics/DynamicBuffer.h"
#include "Engine/Core/Collections/Dictionary.h"
#include "Engine/Core/Types/Guid.h"
class GPUTexture;
class IRenderPipelineDataProxy;
struct RenderContext;
struct RenderLightData;

/// <summary>Camera-independent extinction fields for bounded material volume shadow casters.</summary>
class FLAXENGINE_API VolumeShadowRenderer
{
    GPUTexture* Scratch = nullptr;
    GPUTexture* Emission = nullptr;
    Dictionary<Guid, float> LightStrengths;
public:
    GPUTexture* Atlas = nullptr;
    DynamicTypedBuffer Descriptors;
    int32 Count = 0;
    int32 Dropped = 0;
    VolumeShadowRenderer();
    ~VolumeShadowRenderer();
    void Clear();
    float GetStrength(const Guid& id) const;
    void Build(const Array<IRenderPipelineDataProxy*>& objects, RenderContext& context, const Array<RenderLightData*>& lights,
               int32 resolution, int32 samples, int32 maxCasters, float distance);
    NON_COPYABLE(VolumeShadowRenderer);
};
