// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
class GPUTexture;
/// <summary>Geometry diagnostic views. Values match the default Editor compositor's Display parameter.</summary>
API_ENUM() enum class GeometryDebugMode
{
    Wireframe = 18, LODPreview = 19, VertexColors = 20, LightmapUVsDensity = 21,
    MaterialComplexity = 22, QuadOverdraw = 23, LightOverlap = 24, PhysicsColliders = 25,
};
/// <summary>Draws editor geometry diagnostics from explicit object/light inputs into isolated scratch attachments.</summary>
API_CLASS() class FLAXENGINE_API GeometryDebugStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(GeometryDebugStage);
    struct Frame { RenderBuffers* Buffers = nullptr; GPUTexture* Color = nullptr; GPUTexture* Output = nullptr; void* DebugContext = nullptr; };
    Array<Frame> Views;
public:
    /// <summary>The diagnostic to render when Mode is not connected.</summary>
    API_FIELD() GeometryDebugMode Mode = GeometryDebugMode::Wireframe;
    ~GeometryDebugStage() override;
    void Configure(const String& settings) override;
    void Init() override;
    bool IsInputOptional(const String& name) const override { return name == TEXT("Color"); }
    void OnBeginFrame(RenderPipeline*) override;
    StageResult Render(RenderPipeline*) override;
    GPUResource* GetOutputGPUResource(const String& name, int32 view) const override;
};
