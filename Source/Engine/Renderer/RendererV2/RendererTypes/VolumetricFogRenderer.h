// Copyright (c) Wojciech Figat. All rights reserved.

#pragma once

#include "Engine/Renderer/RendererPass.h"
#include "Engine/Graphics/GPUPipelineStatePermutations.h"

class MaterialVolumeRenderer;
struct VolumetricFogOptions;
struct RenderSpotLightData;
struct RenderPointLightData;

/// <summary>
/// Volumetric fog rendering service.
/// </summary>
class FLAXENGINE_API VolumetricFogRenderer : public RendererPassBase
{
public:
    // Data used by particle material for rasterization into Volumetric Fog buffers (see VolumeParticleMaterialShader)
    struct CustomData
    {
        GPUShader* Shader;
        Float3 GridSize;
        float VolumetricFogMaxDistance;
        Float4 GridSliceParameters;
        int32 ParticleIndex;
    };

private:
    AssetReference<Shader> _shader;
    GPUShaderProgramCS* _csInitialize = nullptr;
    ComputeShaderPermutation<4> _csLightScattering;
    GPUShaderProgramCS* _csFinalIntegration = nullptr;
    GPUPipelineStatePermutationsPs<4> _psInjectLight;
    GPUBuffer* _vbCircleRasterize = nullptr;
    GPUBuffer* _ibCircleRasterize = nullptr;
    bool _isSupported = false;
    bool ArrayShadows = false;

public:
    /// <summary>
    /// Renders the volumetric fog (generates integrated light scattering 3D texture). Does nothing if feature is disabled or not supported.
    /// </summary>
    /// <param name="renderContext">The rendering context.</param>
    explicit VolumetricFogRenderer(bool arrayShadows = false) : ArrayShadows(arrayShadows) {}
    void Render(RenderContext& renderContext, MaterialVolumeRenderer* materials = nullptr, float sdfTraceDistance = 0);

private:
    bool Init(struct FrameCache& cache, RenderContext& renderContext, GPUContext* context, const MaterialVolumeRenderer* materials);
    bool InitSphereRasterize(FrameCache& cache, struct RasterizeSphere& sphere, RenderView& view, const Float3& center, float radius);
    GPUTextureView* GetLocalShadowedLightScattering(FrameCache& cache, RenderContext& renderContext, GPUContext* context) const;
    void InitCircleBuffer();
    template<typename T>
    void RenderRadialLight(FrameCache& cache, RenderContext& renderContext, GPUContext* context, T& light, struct PerLight& perLight, GPUConstantBuffer* cb2);
#if COMPILE_WITH_DEV_ENV
    void OnShaderReloading(Asset* obj)
    {
        // TODO: this should reload all Materials that use VolumeParticleMaterialShader
        _psInjectLight.Release();
        _csInitialize = nullptr;
        _csLightScattering.Clear();
        _csFinalIntegration = nullptr;
        invalidateResources();
    }
#endif

public:

    bool IsSupported() const { return _isSupported; }
    // [RendererPass]
    String ToString() const override;
    bool Init() override;
    void Dispose() override;

protected:

    // [RendererPass]
    bool setupResources() override;
};
