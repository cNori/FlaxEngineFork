// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
#include "Engine/Graphics/PostProcessEffect.h"
class GPUTexture;
/// <summary>Routes explicitly categorized UI/editor drawing providers into graph-owned color targets.</summary>
API_CLASS(Abstract) class FLAXENGINE_API OverlayStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(OverlayStage);
    struct Frame { GPUTexture* Targets[2] = {}; GPUTexture* Output = nullptr; };
    Array<Frame> Frames;
protected:
    virtual RenderPipelineOverlayCategory GetCategory() const { return RenderPipelineOverlayCategory::Custom; }
public:
    ~OverlayStage() override;
    void Init() override;
    void OnBeginFrame(RenderPipeline* pipeline) override;
    StageResult Render(RenderPipeline* pipeline) override;
    GPUResource* GetOutputGPUResource(const String& name, int32 view) const override;
};
