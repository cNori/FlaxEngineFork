// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
class GPUTexture;
/// <summary>Shared attachment ports for geometry append stages that preserve upstream color, depth and GBuffer targets.</summary>
API_CLASS(Abstract) class FLAXENGINE_API GeometryGBufferStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(GeometryGBufferStage);
    struct ViewState { RenderBuffers* Buffers = nullptr; GPUTexture* Color = nullptr; const RenderPipelineViewpoint* Viewpoint = nullptr; };
    Array<ViewState> Views;
protected:
    StageResult Publish(RenderPipeline* pipeline);
public:
    void Init() override;
    void OnBeginFrame(RenderPipeline* pipeline) override;
    GPUResource* GetOutputGPUResource(const String& name, int32 view) const override;
    RenderBuffers* GetOutputRenderBuffers(const String& name, int32 view) const override;
    const RenderPipelineViewpoint* GetOutputViewpoint(const String& name, int32 view) const override;
};
