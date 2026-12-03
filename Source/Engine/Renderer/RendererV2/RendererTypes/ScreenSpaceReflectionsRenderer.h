// Copyright (c) Wojciech Figat. All rights reserved.

#pragma once

#include "Engine/Renderer/RendererPass.h"
#include "Engine/Graphics/GPUPipelineStatePermutations.h"
#include "Engine/Content/Assets/Model.h"
#include "Engine/Content/Assets/Shader.h"
#include "GlobalSDFRenderer.h"
#include "SurfaceAtlasRenderer.h"
#include "MultiScalerRenderer.h"

enum class ResolutionMode : int32;

/// <summary>
/// Screen Space Reflections rendering service
/// </summary>
/// <remarks>
/// The following implementation is using Stochastic Screen-Space Reflections algorithm based on:
/// https://www.slideshare.net/DICEStudio/stochastic-screenspace-reflections
/// It's well optimized and provides solid visual effect.
///
/// Algorithm steps:
/// 1) Downscale depth [optional]
/// 2) Ray trace
/// 3) Resolve rays
/// 4) Temporal blur [optional]
/// 5) Return radiance and confidence to the explicit reflection combine stage
/// </remarks>
/// <seealso cref="RendererPass{ScreenSpaceReflectionsRenderer}" />
class FLAXENGINE_API ScreenSpaceReflectionsRenderer : public RendererPassBase
{
private:
    MultiScalerRenderer _scaler;
    GPUPipelineStatePermutationsPs<2> _psRayTracePass;
    GPUPipelineStatePermutationsPs<4> _psResolvePass;
    GPUPipelineState* _psCombinePass = nullptr;
    GPUPipelineState* _psTemporalPass = nullptr;
    AssetReference<Shader> _shader;
    AssetReference<Texture> _preIntegratedGF;

public:
    ScreenSpaceReflectionsRenderer();
    /// <summary>Returns the stock SSR trace resolution selected by the view settings.</summary>
    static Int2 GetTraceSize(int32 width, int32 height, ResolutionMode requested);
    /// <summary>
    /// Perform SSR rendering for the input task (blends reflections to given texture using alpha blending).
    /// </summary>
    /// <param name="renderContext">The rendering context.</param>
    /// <param name="reflectionsRT">Temporary buffer to use for the reflections pass</param>
    /// <param name="lightBuffer">Light buffer</param>
    /// <remarks>Result buffer with SSR contents to mix (null if not rendered). Free via RenderTargetPool after use.</remarks>
    GPUTexture* Render(RenderContext& renderContext, GPUTextureView* reflectionsRT, GPUTextureView* lightBuffer,
        GPUTexture*& temporalHistory, uint64& lastHistoryFrame, bool forceResetHistory,
        const GlobalSDFRenderer::BindingData* sdf = nullptr, const SurfaceAtlasRenderer::BindingData* atlas = nullptr);

private:
#if COMPILE_WITH_DEV_ENV
    void OnShaderReloading(Asset* obj);
#endif

public:
    // [RendererPass]
    String ToString() const override;
    bool Init() override;
    void Dispose() override;

protected:
    // [RendererPass]
    bool setupResources() override;
};
