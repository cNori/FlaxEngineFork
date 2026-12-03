// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
#include "Engine/Scripting/ScriptingObjectReference.h"
#include "../RendererTypes/PostProcessingRenderer.h"
#include "../RendererTypes/EyeAdaptationRenderer.h"
#include "../RendererTypes/ColorGradingRenderer.h"
#include "../RendererTypes/DepthOfFieldRenderer.h"
#include "../RendererTypes/MotionBlurRenderer.h"
class SceneRenderTask;

/// <summary>Applies the final volume-controlled image effects to the completed HDR scene, before UI and editor overlays.</summary>
/// <remarks>Owns its working textures. The input scene and GBuffer remain available to other graph branches.</remarks>
API_CLASS() class FLAXENGINE_API PostProcessingStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(PostProcessingStage);
    struct Frame
    {
        ScriptingObjectReference<SceneRenderTask> Task;
        Guid TaskID = Guid::Empty;
        int32 ViewIndex = 0;
        GPUTexture* Targets[2] = {};
        GPUTexture* Output = nullptr;
        GPUTexture* SceneColor = nullptr;
        RenderBuffers* Buffers = nullptr;
        uint64 LastFrame = 0;
        bool Applied = false;
    };
    Array<Frame*> Storage;
    Array<Frame*> Views;
    PostProcessingRenderer Composite;
    EyeAdaptationRenderer Exposure;
    ColorGradingRenderer ColorGrading;
    DepthOfFieldRenderer DepthOfField;
    MotionBlurRenderer MotionBlur;
    bool Initialized = false;
    void ReleaseFrame(Frame* frame);
public:
    ~PostProcessingStage() override;
    void Init() override;
    void OnBeginFrame(RenderPipeline* pipeline) override;
    StageResult Render(RenderPipeline* pipeline) override;
    GPUResource* GetOutputGPUResource(const String& name, int32 view) const override;
    RenderBuffers* GetOutputRenderBuffers(const String& name, int32 view) const override;
};
