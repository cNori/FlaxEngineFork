// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
/// <summary>Publishes an image only when its Enable condition succeeds. No GPU copy is issued.</summary>
API_CLASS() class FLAXENGINE_API ImageGateStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(ImageGateStage);
    Array<GPUResource*> Outputs;
public:
    void Init() override;
    void OnBeginFrame(RenderPipeline*) override { Outputs.Clear(); }
    StageResult Render(RenderPipeline* pipeline) override;
    GPUResource* GetOutputGPUResource(const String& name,int32 view) const override { return name==TEXT("Color") && view>=0 && view<Outputs.Count() ? Outputs[view] : nullptr; }
};
