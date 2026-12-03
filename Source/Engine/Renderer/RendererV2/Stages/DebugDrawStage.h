// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
#include "../RendererTypes/RenderPipelineDebugDrawData.h"
class GPUTexture;

/// <summary>Draws a batched CPU primitive submission over a copy of the editor scene image.</summary>
API_CLASS() class FLAXENGINE_API DebugDrawStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(DebugDrawStage);
    struct Frame { GPUTexture* Color=nullptr; GPUTexture* Output=nullptr; void* Context=nullptr; };
    Array<Frame> Frames;
public:
    /// <summary>Disabled forwards Color without drawing or allocating a debug target.</summary>
    API_FIELD() bool Enabled = true;
    /// <summary>Debug categories drawn by this stage, independently of other stage instances.</summary>
    API_FIELD() RenderPipelineDebugDrawCategory Categories = RenderPipelineDebugDrawCategory::All;
    void Configure(const String& settings) override;
    ~DebugDrawStage() override;
    void Init() override;
    bool IsInputOptional(const String& name) const override { return name == TEXT("Primitives"); }
    void OnBeginFrame(RenderPipeline* pipeline) override;
    StageResult Render(RenderPipeline* pipeline) override;
    GPUResource* GetOutputGPUResource(const String& name,int32 view) const override;
};
