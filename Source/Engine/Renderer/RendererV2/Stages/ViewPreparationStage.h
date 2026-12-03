// Copyright (c) Wojciech Figat. All rights reserved.

#pragma once
#include "Engine/Scripting/ScriptingObjectReference.h"

#include "RenderPipelineStage.h"
#include "../RendererTypes/RenderPipelineViewpoint.h"

class RenderBuffers;
class GPUTexture;
class SceneRenderTask;

/// <summary>Allocates per-view attachments and prepares raster jitter and camera history before geometry selection.</summary>
API_CLASS() class FLAXENGINE_API ViewPreparationStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(ViewPreparationStage);

    struct ViewState
    {
        ScriptingObjectReference<SceneRenderTask> Task;
        Guid TaskID = Guid::Empty;
        int32 ViewIndex = 0;
        RenderBuffers* Buffers = nullptr;
        GPUTexture* Color = nullptr;
        bool Valid = false;
        bool HistoryValid = false;
        bool WasTemporal = false;
        bool HadMotionVectors = false;
        uint64 LastFrame = 0;
        int32 JitterIndex = 0;
        Matrix PreviousVP = Matrix::Identity;
        Matrix PreviousProjection = Matrix::Identity;
        Vector3 PreviousOrigin = Vector3::Zero;
        Float4 PreviousJitter = Float4::Zero;
        RenderPipelineViewpoint PreparedView;
    };

    Array<ViewState*> Views;
    Array<ViewState*> ViewStorage;
    void ReleaseView(ViewState* view);

public:
    ~ViewPreparationStage() override;

    /// <summary>Allow temporal jitter when enabled by the view settings. Disable for stable buffer inspection.</summary>
    API_FIELD() bool UseTemporalAA = true;
    /// <summary>Generate camera and object motion even when temporal anti-aliasing is disabled.</summary>
    API_FIELD() bool GenerateMotionVectors = false;
    void Configure(const String& settings) override;
    void Init() override;
    void OnBeginFrame(RenderPipeline* pipeline) override;
    StageResult Render(RenderPipeline* pipeline) override;
    GPUResource* GetOutputGPUResource(const String& name, int32 viewpointIndex) const override;

    const RenderPipelineViewpoint* GetOutputViewpoint(const String& name, int32 viewpointIndex) const override;
    RenderBuffers* GetOutputRenderBuffers(const String& name, int32 viewpointIndex) const override;

};
