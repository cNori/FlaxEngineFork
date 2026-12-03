// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "../RendererTypes/MaterialVolumeRenderer.h"
#include "Engine/Scripting/ScriptingObjectReference.h"
#include "RenderPipelineStage.h"
#include "../RendererTypes/RenderPipelineWorldScene.h"

/// <summary>Shared per-view resource ownership for world-lighting stages.</summary>
API_CLASS(Abstract) class FLAXENGINE_API WorldLightingStageBase : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(WorldLightingStageBase);

protected:
    struct Frame
    {
        RenderPipelineWorldScene Scene;
        MaterialVolumeRenderer MaterialVolumes;
        ScriptingObjectReference<SceneRenderTask> Task;
        Guid TaskID = Guid::Empty;
        int32 ViewIndex = 0;
        Vector3 HistoryOrigin = Vector3::Zero;
        Matrix HistoryViewProjection = Matrix::Identity;
        bool HasHistory = false;
        GPUTexture* Output = nullptr;
        GPUTexture* Debug = nullptr;
        GPUTexture* Color = nullptr;
        GPUTexture* Reflections = nullptr;
        bool Valid = false;
    };
    Array<Frame*> Frames;
    Array<Frame*> Storage;
    void ReleaseFrame(Frame* frame);
    bool KernelInitialized = false;
    bool WarnedDebugUnavailable = false;
    void PublishUnavailableDebug(Frame& frame, RenderContext& context, const String& reason);
    void AddWorldInputs(bool objects, bool lights);
    Frame* PrepareFrame(RenderPipeline* pipeline, const RenderPipelineWorldResources* input, RenderContext& context, bool collectGeometry,
                        bool collectLights);
    GPUTexture* PrepareColor(Frame& frame, GPUTexture* input);

public:
    ~WorldLightingStageBase() override;
    void OnBeginFrame(RenderPipeline* pipeline) override;
    const RenderPipelineWorldResources* GetOutputWorldResources(const String& name, int32 view) const override;
};
