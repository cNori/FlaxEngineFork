// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "Engine/Core/Collections/Array.h"
#include "Engine/Renderer/DrawCall.h"
#include "Engine/Content/Assets/ModelBase.h"
class IRenderPipelineDataProxy;
class GPUTexture;
class Mesh;
class Model;
class ParticleBuffer;
struct RenderContext;

/// <summary>A bounded medium: culling hull and bounds are separate from the signed distance field defining its interior.</summary>
/// <remarks>Borrowed for the current graph execution. The field uses the model SDF convention: (sample * 2 - 1) * MaxDistance, in local centimetres.
/// Draw.World maps into the view origin. MinimumScale converts a local distance into a conservative world-space march step under non-uniform scaling.</remarks>
struct RenderPipelineVolumeDefinition
{
    DrawCall Draw;
    const Mesh* Hull = nullptr;
    BoundingBox Bounds;
    BoundingBox LocalBounds;
    Float2 DepthBounds;
    ModelBase::SDFData Field;
    bool HasField = false;
    bool IsWorld = false;
    bool HasAnalyticBox = false;
    bool HasAnalyticSphere = false;
    bool HasParticleUnion = false;
    Model* ParticleModel = nullptr;
    float ParticleBlendRadius = 0;
    ParticleBuffer* Particles = nullptr;
    uint32 ParticleIndex = 0;
    Matrix ParticleWorld = Matrix::Identity;
    Matrix ParticleMaterialWorld = Matrix::Identity;
    float MinimumScale = 1;
};

/// <summary>Collects SDF-defined participating media independently of height fog; mesh bounds only cull the march.</summary>
class FLAXENGINE_API MaterialVolumeRenderer
{
    Array<RenderPipelineVolumeDefinition> Volumes;
    class GPUBuffer* ParticleUnionBuffer = nullptr;
public:
    MaterialVolumeRenderer() = default;
    ~MaterialVolumeRenderer();
    NON_COPYABLE(MaterialVolumeRenderer);
    float Distance = 0;
    int32 MissingFields = 0;
    int32 DrawCalls = 0;
    int32 RaySamples = 64;
    bool HadVolumes = false;
    bool HasVolumes() const { return Volumes.HasItems(); }
    bool HasWorldVolume() const { for(const auto& volume:Volumes)if(volume.IsWorld)return true;return false; }
    const Array<RenderPipelineVolumeDefinition>& GetDefinitions() const { return Volumes; }
    void Collect(const Array<IRenderPipelineDataProxy*>& objects, RenderContext& context, float maximumDistance);
    void Collect(const Array<IRenderPipelineDataProxy*>& objects, RenderContext& context, float maximumDistance, bool shadowCasters);
    void CollectParticles(RenderContext& context, float maximumDistance, bool shadowCasters = false);
    bool CollectWorld(MaterialBase* material,RenderContext& context,float maximumDistance);
    void Render(RenderContext& context, GPUTexture* coefficients, GPUTexture* emission, const Float4& sliceParameters);
    void Render(RenderContext& context, GPUTexture* coefficients, GPUTexture* emission, const Float4& sliceParameters, const Float4& viewUV);
    void Render(RenderContext& context, GPUTexture* coefficients, GPUTexture* emission, const Float4& sliceParameters, const Float4& viewUV, int32 raySamples, GPUTexture* chromatic = nullptr);
};
