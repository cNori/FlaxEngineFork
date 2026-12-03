// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
class GPUTexture;
class GPUPipelineState;

/// <summary>Draws opaque mesh geometry with a stable pseudo-random color per transform ID, reading the shared GPU transform table.</summary>
API_CLASS() class FLAXENGINE_API TransformIDDebugStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(TransformIDDebugStage);
    struct ViewState
    {
        GPUTexture* Color = nullptr;
        GPUTexture* Depth = nullptr;
        bool Valid = false;
    };
    Array<ViewState> Views;
    GPUPipelineState* State = nullptr;
public:
    ~TransformIDDebugStage() override;
    void Init() override;
    void OnBeginFrame(RenderPipeline* pipeline) override;
    StageResult Render(RenderPipeline* pipeline) override;
    GPUResource* GetOutputGPUResource(const String& name, int32 viewpointIndex) const override;
};
