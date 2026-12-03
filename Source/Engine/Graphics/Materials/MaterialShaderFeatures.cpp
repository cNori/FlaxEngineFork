// Copyright (c) Wojciech Figat. All rights reserved.

#include "MaterialShaderFeatures.h"
#include "Engine/Renderer/RendererV2/RendererTypes/IRenderPipelineWorldScene.h"
#include "Engine/Renderer/RendererV2/RendererTypes/RenderPipelineShadowData.h"
#include "Engine/Renderer/RendererV2/RendererTypes/VolumeShadowRenderer.h"
#include "Engine/Renderer/RendererV2/RendererTypes/RenderPipelineLightVisibility.h"
#include "Engine/Graphics/GPUBuffer.h"
#include "Engine/Graphics/RenderContext.h"
#include "Engine/Graphics/RenderBuffers.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include "Engine/Renderer/RenderList.h"
#include "Engine/Renderer/Lighting/ShadowsPass.h"
#include "Engine/Renderer/Utils/GlobalSignDistanceFieldPass.h"
#if USE_EDITOR
#include "Engine/Renderer/Lightmaps.h"
#endif
#include "Engine/Content/Content.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Level/Scene/Lightmap.h"
#include "Engine/Level/Actors/EnvironmentProbe.h"
#include "Engine/Renderer/Reflections/ReflectionsPass.h"

void ForwardShadingFeature::Bind(MaterialShader::BindParameters& params, Span<byte>& cb, int32& srv)
{
    auto cache = params.RenderContext.List;
    auto& view = params.RenderContext.View;
    auto& drawCall = *params.DrawCall;
    auto& data = *(Data*)cb.Get();
    ASSERT_LOW_LAYER(cb.Length() >= sizeof(Data));
    const int32 envProbeShaderRegisterIndex = srv + 0;
    const int32 skyLightShaderRegisterIndex = srv + 1;
    const int32 shadowsBufferRegisterIndex = srv + 2;
    const int32 shadowMapShaderRegisterIndex = srv + 3;
    const int32 volumetricFogTextureRegisterIndex = srv + 4;
    const int32 preIntegratedGFRegisterIndex = srv + 5;
    const bool canUseShadow = view.Pass != DrawPass::Depth;

    const auto* v2Shadows = canUseShadow && EnumHasAnyFlags(view.Flags, ViewFlags::Shadows) ? params.RenderContext.ForwardShadows : nullptr;
    // Volume availability is independent of the height-fog actor's skip range.
    params.GPUContext->BindSR(srv+14,cache->Fog.VolumetricTransmissionTexture);
    data.V2ShadowData = Float3(v2Shadows && v2Shadows->Valid ? 1.0f : 0.0f, 0, cache->Fog.VolumetricTransmissionTexture ? 2.0f : cache->Fog.VolumetricFogTexture ? 1.0f : 0.0f);
    if (!v2Shadows || !v2Shadows->Valid)
        v2Shadows = nullptr;
    const auto* volumeShadows = v2Shadows ? v2Shadows->VolumeShadows : nullptr;
    params.GPUContext->BindSR(srv + 12, volumeShadows && volumeShadows->Count ? volumeShadows->Atlas->ViewVolume() : nullptr);
    params.GPUContext->BindSR(srv + 13, volumeShadows && volumeShadows->Count ? volumeShadows->Descriptors.GetBuffer()->View() : nullptr);
    for (int32 i = 0; i < 5; i++)
        params.GPUContext->UnBindSR(srv + 6 + i);
    const auto bindV2Shadow = [&](ShaderLightData& shaderLight, const RenderLightData& light, int32 slot) {
        shaderLight.Dummy0 = volumeShadows ? volumeShadows->GetStrength(light.ID) : 0;
        if (!v2Shadows)
            return;
        const auto* address = v2Shadows->LightAddresses.TryGet(light.ID);
        const auto* atlas = v2Shadows->LightAtlases.TryGet(light.ID);
        if (address && atlas && *atlas)
        {
            shaderLight.ShadowsBufferAddress = *address;
            params.GPUContext->BindSR(srv + 6 + slot, (*atlas)->ViewArray());
        }
    };

    // Set fog input
    data.ExponentialHeightFog = cache->Fog.ExponentialHeightFogData;
    data.VolumetricFogData = cache->Fog.VolumetricFogData;
    params.GPUContext->BindSR(volumetricFogTextureRegisterIndex, cache->Fog.VolumetricFogTexture);

    // Set directional light input
    GPUTexture* shadowMapAtlas = nullptr;
    if (cache->DirectionalLights.HasItems())
    {
        const auto& dirLight = cache->DirectionalLights.First();
        GPUBufferView* shadowsBuffer = nullptr;
        if (!v2Shadows && canUseShadow && dirLight.HasShadow)
            ShadowsPass::GetShadowAtlas(params.RenderContext.Buffers, shadowMapAtlas, shadowsBuffer);
        const bool useShadow = shadowMapAtlas && canUseShadow && dirLight.HasShadow;
        dirLight.SetShaderData(data.DirectionalLight, useShadow);
        bindV2Shadow(data.DirectionalLight, dirLight, 0);
        params.GPUContext->BindSR(shadowsBufferRegisterIndex, shadowsBuffer);
    }
    else
    {
        Platform::MemoryClear(&data.DirectionalLight, sizeof(data.DirectionalLight));
        params.GPUContext->UnBindSR(shadowsBufferRegisterIndex);
    }
#if PLATFORM_WEB
    // WebGPU expects the TextureSampleType::Depth but it will be default TextureSampleType::Float if shadow map atlas texture is missing so bind a dummy one
    if (!shadowMapAtlas)
    {
        static GPUTexture* DummyShadowMap = nullptr;
        if (!DummyShadowMap)
        {
            DummyShadowMap = GPUDevice::Instance->CreateTexture(TEXT("Dummy Shadow Map"));
            DummyShadowMap->Init(GPUTextureDescription::New2D(1, 1, PixelFormat::D32_Float, GPUTextureFlags::ShaderResource | GPUTextureFlags::DepthStencil));
            SetWebGPUTextureViewSampler(DummyShadowMap->View(), GPU_WEBGPU_SAMPLER_TYPE_DEPTH);
        }
        shadowMapAtlas = DummyShadowMap;
    }
#endif
    params.GPUContext->BindSR(shadowMapShaderRegisterIndex, shadowMapAtlas);

    if (v2Shadows)
        params.GPUContext->BindSR(shadowsBufferRegisterIndex, v2Shadows->Projections.GetBuffer()->View());

    // Set sky light
    if (cache->SkyLights.HasItems())
    {
        auto& skyLight = cache->SkyLights.First();
        skyLight.SetShaderData(data.SkyLight, false);
        params.GPUContext->BindSR(skyLightShaderRegisterIndex, skyLight.CubemapImageView);
    }
    else
    {
        Platform::MemoryClear(&data.SkyLight, sizeof(data.SkyLight));
        params.GPUContext->UnBindSR(skyLightShaderRegisterIndex);
    }

    // Set reflection probe data
    bool noEnvProbe = true;
    // TODO: optimize env probe searching for a transparent material - use spatial cache for renderer to find it
    const BoundingSphere objectBounds(drawCall.ObjectPosition, drawCall.ObjectRadius);
    float minDistanceSq = MAX_float;
    GPUTexture* envProbeTexture = nullptr;
    for (int32 i = 0; i < cache->EnvironmentProbes.Count(); i++)
    {
        const RenderEnvironmentProbeData& probe = cache->EnvironmentProbes.Get()[i];
        const float sphereCullDistance = (float)objectBounds.Radius + probe.Radius;
        const float distanceSq = Float3::DistanceSquared(probe.Position, objectBounds.Center);
        if (distanceSq <= sphereCullDistance * sphereCullDistance && distanceSq < minDistanceSq)
        {
            noEnvProbe = false;
            minDistanceSq = distanceSq;
            envProbeTexture = probe.Texture;
            probe.SetShaderData(data.EnvironmentProbe);
        }
    }
    if (noEnvProbe)
        Platform::MemoryClear(&data.EnvironmentProbe, sizeof(data.EnvironmentProbe));
    params.GPUContext->BindSR(envProbeShaderRegisterIndex, envProbeTexture);
    // TODO: find a better way to find this texture (eg. cache GPUTextureView* handle within ForwardShading cache for a whole frame)
    static AssetReference<Texture> PreIntegratedGF = Content::LoadAsyncInternal<Texture>(PRE_INTEGRATED_GF_ASSET_NAME);
    params.GPUContext->BindSR(preIntegratedGFRegisterIndex, PreIntegratedGF->GetTexture());

    // Keep forward light selection wide enough to include the fading fog halo.
    const auto& fogData = cache->Fog.ExponentialHeightFogData;
    const float haloRadius = fogData.FogDensity > 0 ? fogData.ScatteringSettings.X * fogData.ScatteringAlbedoIntensity.W : 0;
    // Set local lights
    const auto* visibility = params.RenderContext.LightVisibility;
    data.V2ShadowData.Y = visibility && visibility->Values ? 1.0f : 0.0f;
    params.GPUContext->BindSR(srv + 11, visibility && visibility->Values ? visibility->Values->View() : nullptr);
    Platform::MemoryClear(data.LocalLightVisibility, sizeof(data.LocalLightVisibility));
    for(int i=0;i<MaxLocalLights;i++)
    {
        params.GPUContext->UnBindSR(srv+15+i);
        params.GPUContext->UnBindSR(srv+19+i);
        data.LocalEmissionRight[i]=Float4::Zero;
        data.LocalEmissionUp[i]=Float4::Zero;
    }
    data.LocalLightsCount = 0;
    // TODO: optimize lights searching for a transparent material - use spatial cache for renderer to find it
    for (int32 i = 0; i < cache->PointLights.Count() && data.LocalLightsCount < MaxLocalLights; i++)
    {
        const auto& light = cache->PointLights[i];
        if (visibility && visibility->IsKnownOccluded(light.ID)) continue;
        if (objectBounds.Intersects(BoundingSphere(light.Position, light.Radius + haloRadius)))
        {
            light.SetShaderData(data.LocalLights[data.LocalLightsCount], false);
            bindV2Shadow(data.LocalLights[data.LocalLightsCount], light, data.LocalLightsCount + 1);
            data.LocalLightVisibility[data.LocalLightsCount] = visibility ? visibility->GetSlot(light.ID) : 0;
            params.GPUContext->BindSR(srv+15+data.LocalLightsCount,light.IESTexture);
            params.GPUContext->BindSR(srv+19+data.LocalLightsCount,light.EmissionTexture);
            data.LocalEmissionRight[data.LocalLightsCount]=Float4(light.EmissionRight,light.EmissionTexture?1.f:0.f);
            data.LocalEmissionUp[data.LocalLightsCount]=Float4(light.EmissionUp,light.IESTexture?1.f:0.f);
            data.LocalLightsCount++;
        }
    }
    for (int32 i = 0; i < cache->SpotLights.Count() && data.LocalLightsCount < MaxLocalLights; i++)
    {
        const auto& light = cache->SpotLights[i];
        if (visibility && visibility->IsKnownOccluded(light.ID)) continue;
        if (objectBounds.Intersects(BoundingSphere(light.Position, light.Radius + haloRadius)))
        {
            light.SetShaderData(data.LocalLights[data.LocalLightsCount], false);
            bindV2Shadow(data.LocalLights[data.LocalLightsCount], light, data.LocalLightsCount + 1);
            data.LocalLightVisibility[data.LocalLightsCount] = visibility ? visibility->GetSlot(light.ID) : 0;
            params.GPUContext->BindSR(srv+15+data.LocalLightsCount,light.IESTexture);
            params.GPUContext->BindSR(srv+19+data.LocalLightsCount,light.EmissionTexture);
            data.LocalEmissionRight[data.LocalLightsCount]=Float4(light.EmissionRight,light.EmissionTexture?1.f:0.f);
            data.LocalEmissionUp[data.LocalLightsCount]=Float4(light.EmissionUp,light.IESTexture?1.f:0.f);
            data.LocalLightsCount++;
        }
    }

    cb = cb.Slice(sizeof(Data));
    srv += SRVs;
}

bool LightmapFeature::Bind(MaterialShader::BindParameters& params, Span<byte>& cb, int32& srv)
{
    auto& drawCall = *params.DrawCall;

    const bool useLightmap = EnumHasAnyFlags(params.RenderContext.View.Flags, ViewFlags::GI)
#if GPU_ENABLE_DEVELOPMENT
            && EnableLightmapsUsage
#endif
            && drawCall.Surface.Lightmap != nullptr;
    if (useLightmap)
    {
        // Bind lightmap textures
        GPUTexture *lightmap0, *lightmap1, *lightmap2;
        drawCall.Features.Lightmap->GetTextures(&lightmap0, &lightmap1, &lightmap2);
        params.GPUContext->BindSR(srv + 0, lightmap0);
        params.GPUContext->BindSR(srv + 1, lightmap1);
        params.GPUContext->BindSR(srv + 2, lightmap2);
    }
    else
    {
        // Free texture slots
        params.GPUContext->UnBindSR(srv + 0);
        params.GPUContext->UnBindSR(srv + 1);
        params.GPUContext->UnBindSR(srv + 2);
    }

    srv += SRVs;
    return useLightmap;
}

bool GlobalIlluminationFeature::Bind(MaterialShader::BindParameters& params, Span<byte>& cb, int32& srv)
{
    auto& data = *(Data*)cb.Get();
    ASSERT_LOW_LAYER(cb.Length() >= sizeof(Data));

    bool useGI = false;
    if (EnumHasAnyFlags(params.RenderContext.View.Flags, ViewFlags::GI))
    {
        switch (params.RenderContext.List->Settings.GlobalIllumination.Mode)
        {
        case GlobalIlluminationMode::DDGI:
        {
            DynamicDiffuseGlobalIlluminationPass::BindingData bindingDataDDGI;
            if (params.RenderContext.WorldScene ? params.RenderContext.WorldScene->GetGI(bindingDataDDGI) : !DDGIRenderer::Get(params.RenderContext.Buffers, bindingDataDDGI))
            {
                useGI = true;

                // Bind DDGI data
                data.DDGI = bindingDataDDGI.Constants;
                params.GPUContext->BindSR(srv + 0, bindingDataDDGI.ProbesData);
                params.GPUContext->BindSR(srv + 1, bindingDataDDGI.ProbesDistance);
                params.GPUContext->BindSR(srv + 2, bindingDataDDGI.ProbesIrradiance);
                params.GPUContext->BindSR(srv + 3, bindingDataDDGI.ProbesRadiance);
            }
            break;
        }
        }
    }
    if (!useGI)
    {
        // Unbind SRVs to prevent issues
        data.DDGI.CascadesCount = 0;
        data.DDGI.FallbackIrradiance = Float4::Zero;
        params.GPUContext->UnBindSR(srv + 0);
        params.GPUContext->UnBindSR(srv + 1);
        params.GPUContext->UnBindSR(srv + 2);
        params.GPUContext->UnBindSR(srv + 3);
    }

    cb = cb.Slice(sizeof(Data));
    srv += SRVs;
    return useGI;
}

bool SDFReflectionsFeature::Bind(MaterialShader::BindParameters& params, Span<byte>& cb, int32& srv)
{
    auto& data = *(Data*)cb.Get();
    ASSERT_LOW_LAYER(cb.Length() >= sizeof(Data));

    bool useSDFReflections = false;
    const bool query=EnumHasAnyFlags(params.DrawCall->Material->GetInfo().FeaturesFlags,MaterialFeaturesFlags::MaterialRayQueries);
    if (query||EnumHasAnyFlags(params.RenderContext.View.Flags, ViewFlags::Reflections))
    {
        if(query||params.RenderContext.List->Settings.ScreenSpaceReflections.TraceMode==ReflectionsTraceMode::SoftwareTracing)
        {
            GlobalSignDistanceFieldPass::BindingData bindingDataSDF;
            GlobalSurfaceAtlasPass::BindingData bindingDataSurfaceAtlas;
            if (params.RenderContext.WorldScene ? (params.RenderContext.WorldScene->GetSDF(bindingDataSDF) && params.RenderContext.WorldScene->GetSurfaceAtlas(bindingDataSurfaceAtlas)) : (!GlobalSDFRenderer::Get(params.RenderContext.Buffers, bindingDataSDF) && !SurfaceAtlasRenderer::Get(params.RenderContext.Buffers, bindingDataSurfaceAtlas)))
            {
                useSDFReflections = true;

                // Bind SDF and Surface Atlas data
                data.GlobalSDF = bindingDataSDF.Constants;
                data.GlobalSurfaceAtlas = bindingDataSurfaceAtlas.Constants;
                params.GPUContext->BindSR(srv + 0, bindingDataSDF.Texture ? bindingDataSDF.Texture->ViewVolume() : nullptr);
                params.GPUContext->BindSR(srv + 1, bindingDataSDF.TextureMip ? bindingDataSDF.TextureMip->ViewVolume() : nullptr);
                params.GPUContext->BindSR(srv + 2, bindingDataSurfaceAtlas.Chunks ? bindingDataSurfaceAtlas.Chunks->View() : nullptr);
                params.GPUContext->BindSR(srv + 3, bindingDataSurfaceAtlas.CulledObjects ? bindingDataSurfaceAtlas.CulledObjects->View() : nullptr);
                params.GPUContext->BindSR(srv + 4, bindingDataSurfaceAtlas.Objects ? bindingDataSurfaceAtlas.Objects->View() : nullptr);
                params.GPUContext->BindSR(srv + 5, bindingDataSurfaceAtlas.AtlasDepth->View());
                params.GPUContext->BindSR(srv + 6, bindingDataSurfaceAtlas.AtlasLighting->View());
            }
        }
    }
    if (!useSDFReflections)
    {
        // Unbind SRVs to prevent issues
        data.GlobalSDF.CascadesCount = 0;
        params.GPUContext->UnBindSR(srv + 0);
        params.GPUContext->UnBindSR(srv + 1);
        params.GPUContext->UnBindSR(srv + 2);
        params.GPUContext->UnBindSR(srv + 3);
        params.GPUContext->UnBindSR(srv + 4);
        params.GPUContext->UnBindSR(srv + 5);
        params.GPUContext->UnBindSR(srv + 6);
    }

    cb = cb.Slice(sizeof(Data));
    srv += SRVs;
    return useSDFReflections;
}

#if USE_EDITOR

void ForwardShadingFeature::Generate(GeneratorData& data)
{
    data.Template = TEXT("Features/ForwardShading.hlsl");
}

void DeferredShadingFeature::Generate(GeneratorData& data)
{
    data.Template = TEXT("Features/DeferredShading.hlsl");
}

void TessellationFeature::Generate(GeneratorData& data)
{
    data.Template = TEXT("Features/Tessellation.hlsl");
}

void LightmapFeature::Generate(GeneratorData& data)
{
    data.Template = TEXT("Features/Lightmap.hlsl");
}

void GlobalIlluminationFeature::Generate(GeneratorData& data)
{
    data.Template = TEXT("Features/GlobalIllumination.hlsl");
}

void SDFReflectionsFeature::Generate(GeneratorData& data)
{
    data.Template = TEXT("Features/SDFReflections.hlsl");
}

void DistortionFeature::Generate(GeneratorData& data)
{
    data.Template = TEXT("Features/Distortion.hlsl");
}

void MotionVectorsFeature::Generate(GeneratorData& data)
{
    data.Template = TEXT("Features/MotionVectors.hlsl");
}

#endif
