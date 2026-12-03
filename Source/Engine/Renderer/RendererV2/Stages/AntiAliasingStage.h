// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
#include "Engine/Scripting/ScriptingObjectReference.h"
#include "Engine/Graphics/PostProcessSettings.h"
#include "../RendererTypes/FXAARenderer.h"
#include "../RendererTypes/SMAARenderer.h"
#include "../RendererTypes/TAARenderer.h"
class SceneRenderTask;
/// <summary>Selects None, FXAA, SMAA or TAA from blended volume settings. None borrows the input unchanged.</summary>
/// <remarks>For TAA, connect Settings to GBuffer and use its prepared Viewpoint for all downstream rendering.</remarks>
API_CLASS() class FLAXENGINE_API AntiAliasingStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(AntiAliasingStage);
    struct Frame
    {
        ScriptingObjectReference<SceneRenderTask> Task;
        Guid TaskID = Guid::Empty;
        int32 ViewIndex = 0;
        GPUTexture* Color = nullptr;
        GPUTexture* Output = nullptr;
        AntialiasingMode LastMode = AntialiasingMode::None;
        bool Valid = false;
    };
    Array<Frame*> Storage;
    Array<Frame*> Views;
    FXAARenderer FXAA;
    SMAARenderer SMAA;
    TAARenderer TAA;
    bool Initialized = false;
    AntialiasingMode ActiveMode = AntialiasingMode::None;
    uint32 HistoryResets = 0;
    void ReleaseFrame(Frame* frame);

public:
    ~AntiAliasingStage() override;
    void Init() override;
    void OnBeginFrame(RenderPipeline* pipeline) override;
    StageResult Render(RenderPipeline* pipeline) override;
    GPUResource* GetOutputGPUResource(const String& name, int32 view) const override;
    /// <summary>The method used by the last rendered view.</summary>
    API_PROPERTY() AntialiasingMode GetActiveMode() const
    {
        return ActiveMode;
    }
    /// <summary>Number of temporal history resets performed by this stage.</summary>
    API_PROPERTY() uint32 GetHistoryResets() const
    {
        return HistoryResets;
    }
};
