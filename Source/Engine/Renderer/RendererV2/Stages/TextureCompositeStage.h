// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
class GPUTexture;
class GPUPipelineState;

/// <summary>Scales and alpha-composites an image over a background without modifying either input. Depth inputs are displayed as
/// grayscale. An unavailable overlay leaves the background visible.</summary>
API_CLASS() class FLAXENGINE_API TextureCompositeStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(TextureCompositeStage);
    struct ViewState
    {
        GPUTexture* Color = nullptr;
        GPUResource* Output = nullptr;
        bool Valid = false;
    };
    Array<ViewState> Views;
    GPUPipelineState* CopyState = nullptr;
    GPUPipelineState* BlendState = nullptr;
    GPUPipelineState* ArrayBlendState = nullptr;

public:
    /// <summary>Overlay rectangle in normalized background coordinates, measured from the top left.</summary>
    API_FIELD() float OverlayX = 0.65f;
    /// <summary>Top of the overlay rectangle, in normalized background coordinates.</summary>
    API_FIELD() float OverlayY = 0.02f;
    /// <summary>Width of the overlay rectangle relative to the background width.</summary>
    API_FIELD() float OverlayWidth = 0.33f;
    /// <summary>Height of the overlay rectangle relative to the background height.</summary>
    API_FIELD() float OverlayHeight = 0.33f;
    /// <summary>Opacity multiplier applied to the overlay alpha, from zero to one.</summary>
    API_FIELD() float Opacity = 1.0f;
    /// <summary>Fit the overlay inside its rectangle without stretching, centered within the rectangle.</summary>
    API_FIELD() bool PreserveAspect = true;
    /// <summary>Use nearest-neighbor sampling for color overlays instead of bilinear filtering.</summary>
    API_FIELD() bool PointSampling = true;
    /// <summary>Array slice to display, or -1 to show every slice in a grid.</summary>
    API_FIELD() int32 OverlaySlice = -1;
    ~TextureCompositeStage() override;
    void Configure(const String& settings) override;
    void Init() override;
    bool IsInputOptional(const String& name) const override { return name == TEXT("Background") || name == TEXT("Overlay") || name == TEXT("Overlay Mask"); }
    void OnBeginFrame(RenderPipeline* pipeline) override;
    StageResult Render(RenderPipeline* pipeline) override;
    GPUResource* GetOutputGPUResource(const String& name, int32 viewpointIndex) const override;
};
