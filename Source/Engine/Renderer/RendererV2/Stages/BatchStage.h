// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "RenderPipelineStage.h"
/// <summary>Sorts selected mesh commands and constructs compatible instancing batches before draw stages execute.</summary>
API_CLASS() class FLAXENGINE_API BatchStage : public RenderPipelineStage
{
    DECLARE_SCRIPTING_TYPE(BatchStage);
    Array<RenderPipelineDrawCommands*> Views;
public:
    void Init() override;
    void OnBeginFrame(RenderPipeline* pipeline) override;
    StageResult Render(RenderPipeline* pipeline) override;
    RenderPipelineDrawCommands* GetOutputDrawCommands(const String& name, int32 view) const override;
};
