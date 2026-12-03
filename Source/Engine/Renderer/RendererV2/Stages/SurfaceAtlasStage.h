// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "WorldLightingStageBase.h"
/// <summary>Explicit SurfaceAtlasStage graph stage with independently owned GPU kernels.</summary>
API_CLASS() class FLAXENGINE_API SurfaceAtlasStage : public WorldLightingStageBase
{
    DECLARE_SCRIPTING_TYPE(SurfaceAtlasStage);
    SurfaceAtlasRenderer Kernel;

public:
    ~SurfaceAtlasStage() override;
    void Init() override;
    StageResult Render(RenderPipeline* pipeline) override;
    GPUResource* GetOutputGPUResource(const String& name, int32 view) const override;
};
