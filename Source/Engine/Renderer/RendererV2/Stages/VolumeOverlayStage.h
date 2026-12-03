// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
#include "Engine/Scripting/ScriptingObjectReference.h"
class SceneRenderTask;
class GPUTexture;
/// <summary>Composes volume-driven image overlays after the completed image. No scene draw collection.</summary>
API_CLASS() class FLAXENGINE_API VolumeOverlayStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(VolumeOverlayStage);
    struct Frame
    {
        ScriptingObjectReference<SceneRenderTask> Task;
        Guid TaskID;
        int32 ViewIndex=0;
        GPUTexture* Targets[2]={};
        GPUTexture* Output=nullptr;
    };
    Array<Frame*> Storage;
    Array<Frame*> Views;
    void Release(Frame* frame);
public:
    ~VolumeOverlayStage() override;
    void Init() override;
    void OnBeginFrame(RenderPipeline*) override;
    StageResult Render(RenderPipeline*) override;
    bool IsInputOptional(const String& name) const override { return name == TEXT("GBuffer") || name == TEXT("Viewpoint"); }
    GPUResource* GetOutputGPUResource(const String& name,int32 view) const override;
};
