// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
#include "Engine/Content/Assets/Shader.h"
#include "Engine/Content/Assets/Model.h"
#include "Engine/Graphics/GPUPipelineStatePermutations.h"
class GPUTexture;

/// <summary>Owns deferred diffuse/specular lighting to the upstream GBuffer. Shadow rendering is a separate stage.</summary>
API_CLASS() class FLAXENGINE_API LightingStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(LightingStage);
    struct ViewState
    {
        GPUTexture* Color = nullptr;
        GPUTexture* WhiteAlbedo = nullptr;
        bool Valid = false;
    };
    Array<ViewState> Views;
    AssetReference<Shader> ShaderAsset;
    AssetReference<Model> SphereModel;
    GPUPipelineStatePermutationsPs<8> DirectionalStates;
    GPUPipelineStatePermutationsPs<16> LocalStates;
    GPUPipelineStatePermutationsPs<16> LocalInsideStates;
    GPUPipelineState* SeedState = nullptr;
    GPUPipelineState* WhiteAlbedoState = nullptr;
    GPUPipelineState* SkyState = nullptr;
    GPUPipelineState* SkyInsideState = nullptr;
    bool DepthBounds = false;
    StageResult PrepareResources();
    void ReleaseStates();
#if COMPILE_WITH_DEV_ENV
    void OnShaderReloading(Asset* asset);
#endif
    uint32 LightCount = 0;
public:
    ~LightingStage() override;
    void Init() override;
    void OnBeginFrame(RenderPipeline* pipeline) override;
    StageResult Render(RenderPipeline* pipeline) override;
    GPUResource* GetOutputGPUResource(const String& name, int32 viewpointIndex) const override;
    API_PROPERTY() uint32 GetLightCount() const { return LightCount; }
};
