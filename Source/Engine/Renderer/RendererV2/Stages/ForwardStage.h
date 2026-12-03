// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
#include "Engine/Content/Assets/Shader.h"
#include "Engine/Content/AssetReference.h"

class GPUTexture;
class IRenderPipelineDataProxy;
class GPUPipelineState;

/// <summary>Draws all registered transparent geometry and distortion in one sorted list over the scene color and opaque depth.</summary>
/// <remarks>Uses registered mesh/light proxies. Forward material lighting currently supports direct/sky lights and environment probes;
/// Directional, point and spot shadows use the optional Shadows input. Fog is not yet exposed by this material path.</remarks>
API_CLASS() class FLAXENGINE_API ForwardStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(ForwardStage);
    struct ViewState
    {
        GPUTexture* Color = nullptr;
        GPUTexture* Output = nullptr; // Borrowed input on frames without forward draws.
    };
    Array<ViewState> Views;
    AssetReference<Shader> DistortionShader;
    GPUPipelineState* DistortionState = nullptr;
    uint32 DrawnMeshes = 0;
#if COMPILE_WITH_DEV_ENV
    void OnShaderReloading(Asset* asset);
#endif
public:
    ~ForwardStage() override;
    void Init() override;
    void OnBeginFrame(RenderPipeline* pipeline) override;
    StageResult Render(RenderPipeline* pipeline) override;
    GPUResource* GetOutputGPUResource(const String& name, int32 viewpointIndex) const override;
    API_PROPERTY() uint32 GetDrawnMeshes() const
    {
        return DrawnMeshes;
    }
};
