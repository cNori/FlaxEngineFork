// Copyright (c) Wojciech Figat. All rights reserved.

#pragma once

#include "RenderPipelineStage.h"
#include "../RendererTypes/ScreenSpaceReflectionsRenderer.h"
#include "Engine/Scripting/ScriptingObjectReference.h"

class SceneRenderTask;

/// <summary>Resolves screen-space reflections with optional screen-miss diagnostics.</summary>
API_CLASS() class FLAXENGINE_API ReflectionsTracingStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(ReflectionsTracingStage);

    struct Frame
    {
        ScriptingObjectReference<SceneRenderTask> Task;
        Guid TaskID = Guid::Empty;
        int32 ViewIndex = 0;
        GPUTexture* Radiance = nullptr;
        GPUTexture* MissMask = nullptr;
        GPUTexture* History = nullptr;
        uint64 LastFrame = 0;
        bool Valid = false;
        bool MaskValid = false;
        bool UsedDDGIFallback = false;
        GPUBuffer* Coverage = nullptr;
        GPUBuffer* CoverageRead = nullptr;
        bool CoveragePending = false;
        Float2 CoverageValue = Float2(-1);
        uint64 CoverageFrame = 0, NextCoverageFrame = 0;
    };
    Array<Frame*> Storage;
    Array<Frame*> Views;
    ScreenSpaceReflectionsRenderer Kernel;
    GPUTexture* EmptyFallback = nullptr;
    AssetReference<Shader> CoverageShader;
    GPUPipelineState* MaskState = nullptr;
    void DrawMissMask(Frame* frame, RenderContext& context);
#if COMPILE_WITH_DEV_ENV
    void OnDiagnosticsReloading(Asset* asset);
#endif
    void UpdateCoverage(Frame* frame);
    bool Initialized = false;
    uint32 HistoryResets = 0;
    void ReleaseFrame(Frame* frame);

public:
    /// <summary>Generate a grayscale mask: white is unresolved in screen space, black is resolved or ineligible.</summary>
    API_FIELD() bool GenerateMissMask = false;
    ~ReflectionsTracingStage() override;
    void Configure(const String& settings) override;
    void Init() override;
    void OnBeginFrame(RenderPipeline* pipeline) override;
    StageResult Render(RenderPipeline* pipeline) override;
    bool IsInputOptional(const String& name) const override { return name == TEXT("GI"); }
    Float2 GetCoverage(SceneRenderTask* task) const;
    GPUResource* GetOutputGPUResource(const String& name, int32 view) const override;
    /// <summary>Number of temporal histories discarded after cuts, skipped frames or disabling the stage.</summary>
    API_PROPERTY() uint32 GetHistoryResets() const { return HistoryResets; }
};
