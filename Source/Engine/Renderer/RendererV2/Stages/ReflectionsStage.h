// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
#include "Engine/Content/AssetReference.h"
#include "Engine/Content/Assets/Shader.h"
#include "Engine/Content/Assets/Model.h"
#include "Engine/Content/Assets/Texture.h"
class GPUTexture;
class GPUPipelineState;

/// <summary>Blends registered sphere/box reflection probes and optional SSR radiance, then applies the material BRDF.</summary>
/// <remarks>SSR generation, GI and probe capture are separate producers. Reflections is raw probe radiance for debugging or SSR
/// fallback.</remarks>
API_CLASS() class FLAXENGINE_API ReflectionsStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(ReflectionsStage);
    struct ViewState
    {
        GPUTexture* Color = nullptr;
        GPUTexture* Reflections = nullptr;
        GPUTexture* Output = nullptr;
        GPUTexture* Debug = nullptr;
        bool DebugValid = false;
        bool Valid = false;
    };
    Array<ViewState> Views;
    AssetReference<Shader> ShaderAsset;
    AssetReference<Model> SphereModel;
    AssetReference<Model> BoxModel;
    AssetReference<Texture> PreIntegratedGF;
    GPUPipelineState* ProbeState = nullptr;
    GPUPipelineState* ProbeInsideState = nullptr;
    GPUPipelineState* CombineState = nullptr;
    GPUPipelineState* DebugState = nullptr;
    GPUTexture* EmptySSR = nullptr;
    bool DepthBounds = false;
    uint32 ProbeCount = 0;
    StageResult PrepareResources();
    void ReleaseStates();
#if COMPILE_WITH_DEV_ENV
    void OnShaderReloading(Asset* asset);
#endif
public:
    ~ReflectionsStage() override;
    void Init() override;
    bool IsInputOptional(const String& name) const override { return name == TEXT("SSR"); }
    void OnBeginFrame(RenderPipeline* pipeline) override;
    StageResult Render(RenderPipeline* pipeline) override;
    GPUResource* GetOutputGPUResource(const String& name, int32 viewpointIndex) const override;
    API_PROPERTY() uint32 GetProbeCount() const
    {
        return ProbeCount;
    }
};
