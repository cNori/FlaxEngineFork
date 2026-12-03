// Copyright (c) Wojciech Figat. All rights reserved.
#pragma once
#include "GeometryGBufferStage.h"
#include "../RendererTypes/MotionVectorsRenderer.h"
/// <summary>Finalizes temporal velocity from completed depth and all upstream opaque draw submissions.</summary>
API_CLASS() class FLAXENGINE_API MotionVectorsStage : public GeometryGBufferStage
{
    DECLARE_SCRIPTING_TYPE(MotionVectorsStage);
    MotionVectorsRenderer Kernel;
    bool Initialized = false;
public:
    ~MotionVectorsStage() override;
    StageResult Render(RenderPipeline* pipeline) override;
};
