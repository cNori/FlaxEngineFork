// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
#include "../RendererTypes/RenderPipelineDrawCommands.h"
#include "Engine/Scripting/ScriptingObjectReference.h"
class SceneRenderTask;

/// <summary>Selects resident geometry LODs and emits mesh commands, without sorting, batching or drawing.</summary>
API_CLASS() class FLAXENGINE_API LODSelectionStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(LODSelectionStage);
    struct ViewState
    {
        ScriptingObjectReference<SceneRenderTask> Task;
        Guid TaskID = Guid::Empty;
        int32 ViewIndex = 0;
        uint64 LastFrame = 0;
        Dictionary<uint64, Matrix> PreviousObjects;
        RenderPipelineDrawCommands Commands;
    };
    Array<ViewState*> Storage;
    Array<ViewState*> Views;
public:
    ~LODSelectionStage() override;
    /// <summary>Select forward and distortion geometry instead of opaque geometry.</summary>
    API_FIELD() bool Forward = false;
    void Configure(const String& settings) override;
    void Init() override;
    void OnBeginFrame(RenderPipeline* pipeline) override;
    StageResult Render(RenderPipeline* pipeline) override;
    RenderPipelineDrawCommands* GetOutputDrawCommands(const String& name, int32 view) const override;
};
