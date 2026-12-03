// Copyright (c) Wojciech Figat. All rights reserved.

#pragma once

#include "Engine/Renderer/RendererPass.h"
#include "HistogramRenderer.h"

/// <summary>
/// Eye adaptation effect based on color buffer luminance.
/// </summary>
class FLAXENGINE_API EyeAdaptationRenderer : public RendererPassBase
{
private:

    AssetReference<Shader> _shader;
    GPUPipelineState* _psManual = nullptr;
    GPUPipelineState* _psLuminanceMap = nullptr;
    GPUPipelineState* _psBlendLuminance = nullptr;
    GPUPipelineState* _psApplyLuminance = nullptr;
    GPUPipelineState* _psHistogram = nullptr;
    bool _canUseHistogram;
    HistogramRenderer Histogram;

public:

    /// <summary>
    /// Performs the eye adaptation effect.
    /// </summary>
    /// <param name="renderContext">The rendering context.</param>
    /// <param name="colorBuffer">The input and output color buffer to apply eye adaptation effect to it.</param>
    void Render(RenderContext& renderContext, GPUTexture* colorBuffer);

private:

#if COMPILE_WITH_DEV_ENV
    void OnShaderReloading(Asset* obj)
    {
        _psManual->ReleaseGPU();
        _psLuminanceMap->ReleaseGPU();
        _psBlendLuminance->ReleaseGPU();
        _psApplyLuminance->ReleaseGPU();
        _psHistogram->ReleaseGPU();
        invalidateResources();
    }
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
