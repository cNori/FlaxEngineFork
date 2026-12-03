// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
#include "../RendererTypes/RenderPipelineWorldResources.h"
#include "Engine/Scripting/ScriptingObjectReference.h"
class SceneRenderTask;
/// <summary>Resolves profiles into an independent volume stack for every task/view.</summary>
API_CLASS() class FLAXENGINE_API VolumeSettingsStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(VolumeSettingsStage);
    struct Frame
    {
        RenderPipelineViewSettings Value;
        ScriptingObjectReference<SceneRenderTask> Task;
        Guid TaskID;
        int32 ViewIndex = 0;
        bool Valid = false;
    };
    Array<Frame*> Storage;
    Array<Frame*> Frames;
public:
    ~VolumeSettingsStage() override;
    void Init() override;
    void OnBeginFrame(RenderPipeline* pipeline) override;
    StageResult Render(RenderPipeline* pipeline) override;
    const RenderPipelineViewSettings* GetOutputViewSettings(const String& name, int view) const override;
    API_FUNCTION() VolumeStack* GetStack(int32 view = 0) const;
};
