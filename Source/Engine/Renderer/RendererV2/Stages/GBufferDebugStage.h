// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
#include "Engine/Content/Assets/Shader.h"
#include "Engine/Content/AssetReference.h"
class GPUTexture;
class GPUPipelineState;

/// <summary>Decoded opaque-buffer visualizations for compositor debug graphs.</summary>
API_ENUM() enum class GBufferDebugMode
{
    Albedo, Normals, Depth, AmbientOcclusion, Roughness, Metalness, Specular,
    SpecularColor, SubsurfaceColor, ShadingModel, Unlit, Emissive, MotionVectors,
};

/// <summary>Converts packed GBuffer data into a readable image without running lighting or post-processing.</summary>
API_CLASS() class FLAXENGINE_API GBufferDebugStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(GBufferDebugStage);
    struct ViewState { GPUTexture* Color = nullptr; bool Valid = false; };
    Array<ViewState> Views;
    AssetReference<Shader> ShaderAsset;
    GPUPipelineState* State = nullptr;
#if COMPILE_WITH_DEV_ENV
    void OnShaderReloading(Asset* asset);
#endif
public:
    /// <summary>The channel decoded from the upstream buffers.</summary>
    API_FIELD() GBufferDebugMode Mode = GBufferDebugMode::Albedo;
    /// <summary>View-space distance in centimeters mapped to white in the logarithmic depth visualization.</summary>
    API_FIELD() float DepthRange = 10000.0f;
    /// <summary>Multiplier for signed screen-space motion; zero motion appears neutral gray.</summary>
    API_FIELD() float MotionScale = 20.0f;
    ~GBufferDebugStage() override;
    void Configure(const String& settings) override;
    void Init() override;
    void OnBeginFrame(RenderPipeline* pipeline) override;
    StageResult Render(RenderPipeline* pipeline) override;
    GPUResource* GetOutputGPUResource(const String& name, int32 viewpointIndex) const override;
};
